// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include <engine/IEngineSound.h>
#include "bone_setup.h"
#include "cdll_int.h"
#include "client_class.h"
#include "dlight.h"
#include "edict.h"
#include "engine/IEngineTrace.h"
#include "igameevents.h"
#include "inputsystem/iinputsystem.h"
#include "interpolatortypes.h"
#include "localize/ilocalize.h"
#include "materialsystem/itexture.h"
#include "networkvar.h"
#include "platforminputdevice.h"
#include "reflect_annotations.h"
#include "usermessages_schema.h"
#include "vphysics_interface.h"
#include "worldsize.h"
#include "../baseplayer.h"
#include "../user_message_register.h"
#include "../cdll_client_int.h"
#include "../reflect_predmap.h"
#include "../reflect_recvtable.h"
#include "../shareddefs.h"
#include "engine/ivmodelinfo.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "../predictable_entity.h"
module ks.client;
import :tempent_kinds;
import :cstrike15.cs_player_ents;


import :entity_kinds;
import std;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.random;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.game.beam_flags;
import ks.game.cstrike15.cs_player_rank_shared;
import ks.game.iplayeranimstate;
import ks.game.tempentity;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.math.vplane;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.exprevaluator;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.interpolatedvar;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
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
import ks.game.ai_activity;
import :cstrike15.cs_team;
import :cstrike15.cs_player_shared;
import :cstrike15.gameui.bonusmapsdatabase;
import :gamevars_shared;
import :precache;
import ks.game.shareddefs;
import :triggers;
import :achievements_and_stats_interface;
import :econ.econ_item_schema_minimal;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.tier1.tracked_ref;
import :cs_player_state;

class CEffectData;
class CIronSightController;
class CNewParticleEffect;
class CUserCmd;
class CAnimationLayer;
class CBaseAnimating;
class CBaseAnimatingOverlay;
class CBaseCombatWeapon;
class CBaseEntity;
class CBasePlayer;
class CBaseViewModel;
class CBaseWeaponWorldModel;
class CCSPlayer;
class CEconItemView;
class CRecipientFilter;
class CTeam;
class CWeaponCSBase;
class CRagdoll;

using namespace ::ks::reflect;

// Comment this back in if you want the cl_minmodels convar to operate as normal.

extern ConVar econ_use_cosmetics;

extern ConVar	spec_freeze_time;
extern ConVar	spec_freeze_traveltime;
extern ConVar	spec_freeze_traveltime_long;
extern ConVar	spec_freeze_distance_min;
extern ConVar	spec_freeze_distance_max;
extern ConVar	spec_freeze_target_fov;
extern ConVar	spec_freeze_target_fov_long;
extern ConVar	spec_freeze_deathanim_time;
extern ConVar	cl_clanid;
extern ConVar	mp_teammates_are_enemies;
extern ConVar	mp_use_respawn_waves;
extern ConVar	mp_respawn_on_death_ct;
extern ConVar   mp_respawn_on_death_t;
extern ConVar	sv_disable_immunity_alpha;
extern ConVar	cl_spec_use_tournament_content_standards;
extern ConVar	sv_spec_use_tournament_content_standards;

extern ConVar mp_playerid_delay;
extern ConVar mp_playerid_hold;

static const float CycleLatchTolerance = 0.15;	// amount we can diverge from the server's cycle before we're corrected

//ConVar sv_magazine_drop_physics( "sv_magazine_drop_physics", "1", FCVAR_REPLICATED | FCVAR_RELEASE, "Players drop physical weapon magazines when reloading." );
//ConVar sv_magazine_drop_time( "sv_magazine_drop_time", "15", FCVAR_REPLICATED | FCVAR_RELEASE, "Duration physical magazines stay in the world.", true, 2.0f, true, 20.0f );
//ConVar sv_magazine_drop_debug( "sv_magazine_drop_debug", "0", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY, "Show a debug marker at mag spawn position." );

class CAddonInfo
{
public:
	const char *m_pAttachmentName;
	const char *m_pWeaponClassName;	// The addon uses the w_ model from this weapon.
	const char *m_pModelName;		//If this is present, will use this model instead of looking up the weapon 
	const char *m_pHolsterName;
};

// These must follow the ADDON_ ordering.
CAddonInfo g_AddonInfo[] = 
{
	{ "grenade0",	"weapon_flashbang",		0, 0 },
	{ "grenade1",	"weapon_flashbang",		0, 0 },
	{ "grenade2",	"weapon_hegrenade",		0, 0 },
	{ "grenade3",	"weapon_smokegrenade",	0, 0 },
	{ "c4",			"weapon_c4",			0, 0 },
	{ "defusekit",	0,						"models/weapons/w_defuser.mdl", 0 },
	{ "primary",	0,						0, 0 },	// Primary addon model is looked up based on m_iPrimaryAddon
	{ "pistol",		0,						0, 0 },	// Pistol addon model is looked up based on m_iSecondaryAddon
	{ "eholster",	0,						"models/weapons/w_eq_eholster_elite.mdl", "models/weapons/w_eq_eholster.mdl" },
	{ "grenade4",	"weapon_decoy",			0, 0 },
	{ "knife",		"weapon_knife",			0, 0 },
	{ "facemask",	0,						"models/player/holiday/facemasks/facemask_skull.mdl", 0 },
	{ "grenade4",	"weapon_tagrenade",	0, 0 },
};

CAddonInfo g_ClientSideAddons[] =
{
	{ "forward",	0,						"models/player/holiday/santahat.mdl", 0 },
	{ "forward",	0,						"models/ghost/ghost.mdl", 0 },
	{ "facemask",	0,						"models/player/holiday/facemasks/facemask_battlemask.mdl", 0 },
};

static constexpr auto SMOKEGRENADE_LIFETIME = 17.5f;

void AddSmokeGrenade( Vector location, int iEntityId )
{
	int nIndex = std::ssize( g_SmokeGrenades ); g_SmokeGrenades.emplace_back();
	g_SmokeGrenades[nIndex].m_flInceptionTime = gpGlobals->curtime;
	g_SmokeGrenades[nIndex].m_vecPosition = location;
	g_SmokeGrenades[nIndex].m_iEntityId = iEntityId;
}

void AddSmokeGrenadeHandle( EHANDLE hGrenade )
{
	for ( int i = 0; i < std::ssize( g_SmokeGrenadeHandles ); i++ )
	{
		if ( g_SmokeGrenadeHandles[i] && g_SmokeGrenadeHandles[i] == hGrenade )
		{
			return;
		}
	}

	g_SmokeGrenadeHandles.push_back( hGrenade );
}

void RemoveSmokeGrenade( Vector location, int iEntityId )
{
	for ( int i = 0; i < std::ssize( g_SmokeGrenades ); i++ )
	{
		if ( g_SmokeGrenades[i].m_iEntityId == iEntityId && g_SmokeGrenades[i].m_vecPosition.DistToSqr( location ) < 0.1f )
		{
			ks::swap_remove( g_SmokeGrenades, i );
			break;
		}
	}
}

void RemoveSmokeGrenadeHandle( EHANDLE hGrenade )
{
	for ( int i = 0; i < std::ssize( g_SmokeGrenadeHandles ); i++ )
	{
		if ( g_SmokeGrenadeHandles[i] && g_SmokeGrenadeHandles[i] == hGrenade )
		{
			ks::swap_remove( g_SmokeGrenadeHandles, i );
			break;
		}
	}
}

bool LineGoesThroughSmoke( Vector from, Vector to, bool grenadeBloat )
{
	float totalSmokedLength = 0.0f;	// distance along line of sight covered by smoke

	// compute unit vector and length of line of sight segment
	//Vector sightDir = to - from;
	//float sightLength = sightDir.NormalizeInPlace();

	const float smokeRadiusSq = SmokeGrenadeRadius * SmokeGrenadeRadius * grenadeBloat * grenadeBloat;
	for( int it=0; it < std::ssize( g_SmokeGrenadeHandles ); it++ )
	{
		float flLengthAdd = 0;
		if ( CSGameRules() )
		{
			CSmokeGrenadeProjectile *pGrenade = static_cast<CSmokeGrenadeProjectile*>(g_SmokeGrenadeHandles[it].Get());
			if ( pGrenade && pGrenade->m_bDidSmokeEffect == true )
			{
				flLengthAdd = CSGameRules()->CheckTotalSmokedLength( smokeRadiusSq, pGrenade->GetAbsOrigin(), from, to );
				// get the totalSmokedLength and check to see if the line starts or stops in smoke.  If it does this will return -1 and we should just bail early
				if ( flLengthAdd == -1 )
					return true;

				totalSmokedLength += flLengthAdd;
			}
		}
	}

	// define how much smoke a bot can see thru
	const float maxSmokedLength = 0.7f * SmokeGrenadeRadius;

	// return true if the total length of smoke-covered line-of-sight is too much
	return (totalSmokedLength > maxSmokedLength);
}

void RemoveAllSmokeGrenades( void )
{
	g_SmokeGrenadeHandles.clear();
}

void TruncatePlayerName( wchar_t *pCleanedHTMLName, int destLen, int nTruncateAt, bool bSkipHTML )
{
    // this code expects the input string to be clean HTML (call MakeStringSafe on it first)

    // This code is smart enough to find HTML style escapements in the strings.
    // anything between a & and a ; is treated as one character. &lt; for example.
    int charsLeft = nTruncateAt+1;

    int bufferPosition = 0;

    bool done = false;
    bool insideEscapement = false;

    while( !done )
    {
        if ( pCleanedHTMLName[bufferPosition] == 0 || charsLeft == 0 )
        {
            done = true;
        }
        else 
        {
			if ( !bSkipHTML )
			{
				if ( insideEscapement )
				{
					if ( pCleanedHTMLName[bufferPosition] == L';' )
					{
						insideEscapement = false;
						charsLeft--;
					}
				}
				else if ( pCleanedHTMLName[bufferPosition] == L'&' )
				{
					insideEscapement = true;
				}
				else
				{
					charsLeft--;
				}
			}

            bufferPosition++;
        }
    }

    if ( charsLeft == 0 )
    {
        if ( ( bufferPosition + 4 ) < destLen )
        {
            V_wcsncpy( pCleanedHTMLName + bufferPosition, L"...", 4 * sizeof( wchar_t ) );
        }
	    else
	    {
		    contract_assert( false && "Destination buffer of insufficient size." );
	    }
    }

}

// -------------------------------------------------------------------------------- //
// Player animation event. Sent to the client when a player fires, jumps, reloads, etc..
// -------------------------------------------------------------------------------- //


IMPLEMENT_CLIENTCLASS_EVENT( CTEPlayerAnimEvent, DT_TEPlayerAnimEvent, CTEPlayerAnimEvent );

IMPLEMENT_REFLECT_TABLE( CTEPlayerAnimEvent, DT_TEPlayerAnimEvent );

IMPLEMENT_REFLECT_PREDMAP( CCSPlayer );

// ----------------------------------------------------------------------------- //
// Client ragdoll entity.
// ----------------------------------------------------------------------------- //

float g_flDieTranslucentTime = 0.6;

IMPLEMENT_REFLECT_CLIENTCLASS( CCSRagdoll, DT_CSRagdoll, CCSRagdoll )

CCSRagdoll::CCSRagdoll():
	m_nGlowObjectHandle(-1)
{
	m_bInitialized = false;
}

CCSRagdoll::~CCSRagdoll() noexcept
{
	DestroyGlowObject();

	PhysCleanupFrictionSounds( this );

	SetRagdollClientSideAddon( 0 );

	DestroyAttachedWearableGibs();
}

void CCSRagdoll::DestroyGlowObject()
{
	if ( m_nGlowObjectHandle >= 0 )
	{
		GlowObjectManager().UnregisterGlowObject( m_nGlowObjectHandle );
		m_nGlowObjectHandle = -1;
	}
}

void CCSRagdoll::AttachWearableGibsFromPlayer( CCSPlayer *pParentPlayer )
{
	/* Removed for partner depot */
}

void CCSRagdoll::DestroyAttachedWearableGibs( void )
{
	/* Removed for partner depot */
}

void CCSRagdoll::GetRagdollInitBoneArrays_Impl( matrix3x4a_t *pDeltaBones0, matrix3x4a_t *pDeltaBones1, matrix3x4a_t *pCurrentBones, float boneDt )
{
	// otherwise use the death pose to set up the ragdoll
	ForceSetupBonesAtTime( pDeltaBones0, gpGlobals->curtime - boneDt );
	GetRagdollCurSequenceWithDeathPose( this, pDeltaBones1, gpGlobals->curtime, m_iDeathPose, m_iDeathFrame );
	SetupBones( pCurrentBones, MAXSTUDIOBONES, BONE_USED_BY_ANYTHING, gpGlobals->curtime );
}

void CCSRagdoll::GetRagdollInitBoneArraysYawMode( matrix3x4a_t *pDeltaBones0, matrix3x4a_t *pDeltaBones1, matrix3x4a_t *pCurrentBones, float boneDt )
{
	// turn off interp so we can setup bones in multiple positions
	SetEffects( EF_NOINTERP );

	// populate bone arrays for current positions and starting velocity positions
	InvalidateBoneCache();
	SetupBones( pCurrentBones, MAXSTUDIOBONES, BONE_USED_BY_ANYTHING, gpGlobals->curtime );
	memcpy( pDeltaBones0, pCurrentBones, sizeof( matrix3x4a_t ) * MAXSTUDIOBONES );

	// set death anim
	CBaseAnimatingOverlay *pRagdollOverlay = GetBaseAnimatingOverlay();
	int n = pRagdollOverlay->GetNumAnimOverlays();
	if ( n > 0 )
	{
		CAnimationLayer *pLastRagdollLayer = pRagdollOverlay->GetAnimOverlay(n-1);
		if ( pLastRagdollLayer )
		{
			pLastRagdollLayer->SetSequence( m_iDeathPose );
			pLastRagdollLayer->SetWeight( 1 );
		}
	}
	SetPoseParameter( LookupPoseParameter( "death_yaw" ), m_flDeathYaw );

	SetAbsOrigin( GetAbsOrigin() );

	// set up bones in velocity adding positions
	InvalidateBoneCache();
	SetupBones( pDeltaBones1, MAXSTUDIOBONES, BONE_USED_BY_ANYTHING, gpGlobals->curtime );

	//fallback
	Vector vecRagdollVelocityPush = m_vecRagdollVelocity;
	
	CCSPlayer *pPlayer = entity_cast<CCSPlayer>( m_hPlayer.Get() );
	if ( pPlayer )
	{
		vecRagdollVelocityPush = pPlayer->m_vecLastAliveLocalVelocity * boneDt;
	}

	if ( vecRagdollVelocityPush.Length() > CS_PLAYER_SPEED_RUN * 3 )
		vecRagdollVelocityPush = vecRagdollVelocityPush.Normalized() * CS_PLAYER_SPEED_RUN * 3;
	
	// apply global extra velocity manually instead of relying on prediction to do it. This means all bones get the same vel...
	for ( int i=0; i<MAXSTUDIOBONES; i++ )
	{
		pDeltaBones1[i].SetOrigin( pDeltaBones0[i].GetOrigin() + vecRagdollVelocityPush );

		//debugoverlay->AddBoxOverlay( pCurrentBones[i].GetOrigin(), -Vector(0.1, 0.1, 0.1), Vector(0.1, 0.1, 0.1), QAngle(0,0,0), 255,0,0,255, 5 );
		////debugoverlay->AddBoxOverlay( pDeltaBones1[i].GetOrigin(), -Vector(0.1, 0.1, 0.1), Vector(0.1, 0.1, 0.1), QAngle(0,0,0), 0,255,0,255, 5 );
		////debugoverlay->AddBoxOverlay( pDeltaBones0[i].GetOrigin(), -Vector(0.1, 0.1, 0.1), Vector(0.1, 0.1, 0.1), QAngle(0,0,0), 0,0,255,255, 5 );
		//debugoverlay->AddLineOverlay( pDeltaBones0[i].GetOrigin(), pDeltaBones1[i].GetOrigin(), 255,0,0, true, 5 );
	}
}

void CCSRagdoll::Interp_Copy( CBaseAnimatingOverlay *pSourceEntity )
{
	if ( !pSourceEntity )
		return;
	
	VarMapping_t *pSrc = pSourceEntity->GetVarMapping();
	VarMapping_t *pDest = GetVarMapping();
    	
	// Find all the VarMapEntry_t's that represent the same variable.
	for ( int i = 0; i < std::ssize( pDest->m_Entries ); i++ )
	{
		VarMapEntry_t *pDestEntry = &pDest->m_Entries[i];
		for ( int j=0; j < std::ssize( pSrc->m_Entries ); j++ )
		{
			VarMapEntry_t *pSrcEntry = &pSrc->m_Entries[j];
			if ( !V_strcmp( pSrcEntry->watcher.GetDebugName(),
				pDestEntry->watcher.GetDebugName() ) )
			{
				pDestEntry->watcher.Copy( pSrcEntry->watcher );
				break;
			}
		}
	}
}

void CCSRagdoll::ApplySemiRandomDirectionalForce( Vector vecDir, float flStrength )
{
	IPhysicsObject *pPhysicsObject = VPhysicsGetObject();

	if( !pPhysicsObject )
		return;
	
	CRagdoll *pIRagdoll = GetIRagdoll();
	if ( pIRagdoll )
	{
		for ( int i=0; i<24; i++ )
		{
			IPhysicsObject *pPhysObj = pIRagdoll->GetElement( i );
			if ( pPhysObj != nullptr )
			{
				pPhysObj->ApplyForceCenter( vecDir * flStrength );
			}
		}
	}

	m_pRagdoll->ResetRagdollSleepAfterTime();
}

ConVar cl_random_taser_bone_y( side_registry(), "cl_random_taser_bone_y", "-1.0", 0, "The Y position used for the random taser force." );
ConVar cl_random_taser_force_y( side_registry(), "cl_random_taser_force_y", "-1.0", 0, "The Y position used for the random taser force." );
ConVar cl_random_taser_power( side_registry(), "cl_random_taser_power", "4000.0", 0, "Power used when applying the taser effect." );

void CCSRagdoll::ApplyRandomTaserForce( void )
{
	IPhysicsObject *pPhysicsObject = VPhysicsGetObject();

	if( !pPhysicsObject )
		return;

	int boneID = LookupBone( RandomInt( 0, 1 ) ? "ValveBiped.Bip01_L_Hand" : "ValveBiped.Bip01_R_Hand" );
	if( boneID < 0 )
	{
		// error, couldn't find a bone matching this name, early out
		contract_assert( false && "couldn't find a bone matching this name, early out" );
		return;
	}
	
	Vector bonePos;
	QAngle boneAngle;
	GetBonePosition( boneID, bonePos, boneAngle );

	bonePos.y += cl_random_taser_bone_y.GetFloat();
	Vector dir( random_valve->RandomFloat( -1.0f, 1.0f ), random_valve->RandomFloat( -1.0f, 1.0f ), cl_random_taser_force_y.GetFloat() );
	VectorNormalize( dir );

	dir *= cl_random_taser_power.GetFloat();  // adjust  strength

	// apply force where we hit it
	pPhysicsObject->ApplyForceOffset( dir, bonePos );	

	// make sure the ragdoll is "awake" to process our updates, at least for a bit
	m_pRagdoll->ResetRagdollSleepAfterTime();

}

void CCSRagdoll::ImpactTrace_Impl( trace_t *pTrace, int iDamageType, const char *pCustomImpactName )
{
	static const float RAGDOLL_IMPACT_MAGNITUDE = 8000.0f;

	IPhysicsObject *pPhysicsObject = VPhysicsGetObject();

	if( !pPhysicsObject )
		return;

	if( !cl_violent_ragdolls.GetBool() )
		return;

	Vector dir = pTrace->endpos - pTrace->startpos;
	
	if ( iDamageType == DMG_BLAST )
	{
		VectorNormalize( dir );
		dir *= RAGDOLL_IMPACT_MAGNITUDE;  // adjust impact strenght
				
		// apply force at object mass center
		pPhysicsObject->ApplyForceCenter( dir );
	}
	else
	{
		Vector hitpos;  
	
		VectorMA( pTrace->startpos, pTrace->fraction, dir, hitpos );
		VectorNormalize( dir );

		// apply force where we hit it (shock/taser is handled with a special death type )
		if ( (iDamageType & DMG_SHOCK ) == 0 )
		{
			// Blood spray!
			float flDamage = 10.0f;
			// This does smaller splotches on the guy and splats blood on the world.
			TraceBleed( flDamage, dir, pTrace, iDamageType );
			FX_CS_BloodSpray( hitpos, dir, flDamage );

			dir *= RAGDOLL_IMPACT_MAGNITUDE;  // adjust impact strenght
			pPhysicsObject->ApplyForceOffset( dir, hitpos );
		}
	}

	m_pRagdoll->ResetRagdollSleepAfterTime();
}

void CCSRagdoll::ValidateModelIndex_Impl( void )
{

	BaseClass::ValidateModelIndex_Impl();
}

void CCSRagdoll::CreateLowViolenceRagdoll( void )
{
	// Just play a death animation.
	// Find a death anim to play.
	int iMinDeathAnim = 9999, iMaxDeathAnim = -9999;
	for ( int iAnim=1; iAnim < 100; iAnim++ )
	{
		char str[512];
		V_snprintf( str, sizeof( str ), "death%d", iAnim );
		if ( LookupSequence( str ) == -1 )
			break;
		
		iMinDeathAnim = std::min( iMinDeathAnim, iAnim );
		iMaxDeathAnim = std::max( iMaxDeathAnim, iAnim );
	}

	if ( iMinDeathAnim == 9999 )
	{
		CreateCSRagdoll();
		return;
	}

	SetNetworkOrigin( m_vecRagdollOrigin );
	SetAbsOrigin( m_vecRagdollOrigin );
	SetAbsVelocity( m_vecRagdollVelocity );

	CCSPlayer *pPlayer = entity_cast<CCSPlayer>( m_hPlayer.Get() );
	if ( pPlayer )
	{
		if ( !pPlayer->IsDormant() && !pPlayer->m_bUseNewAnimstate )
		{
			// move my current model instance to the ragdoll's so decals are preserved.
			pPlayer->SnatchModelInstance( this );
			// copy bodygroup state
			SetBody( pPlayer->GetBody() );
		}

		SetAbsAngles( pPlayer->GetRenderAngles() );
		SetNetworkAngles( pPlayer->GetRenderAngles() );

		if ( pPlayer->m_bUseNewAnimstate )
			AttachWearableGibsFromPlayer( pPlayer );
			//pPlayer->CreateBoneAttachmentsFromWearables( this );

		pPlayer->MoveBoneAttachments( this );
	}

	int iDeathAnim = RandomInt( iMinDeathAnim, iMaxDeathAnim );
	char str[512];
	V_snprintf( str, sizeof( str ), "death%d", iDeathAnim );
	SetSequence( LookupSequence( str ) );
	ForceClientSideAnimationOn();

	Interp_Reset( GetVarMapping() );
}

ConVar cl_ragdoll_workaround_threshold( side_registry(), "cl_ragdoll_workaround_threshold", "4", FCVAR_RELEASE, "Mainly cosmetic, client-only effect: when client doesn't know the last position of another player that spawns a ragdoll, the ragdoll creation is simplified and ragdoll is created in the right place. If you increase this significantly, ragdoll positions on your client may be dramatically wrong, but it won't affect other clients" );
ConVar spec_replay_outline( side_registry(), "spec_replay_outline", "1", FCVAR_CLIENTDLL, "Enable outline selecting victim in hltv replay: 0 - none; 1 - ouline YOU; 2 - outline YOU, with red ragdoll outline; 3 - normal spectator outlines" );

void CCSPlayer::SetSequence_Impl( int nSequence )
{
	if ( m_bUseNewAnimstate && m_PlayerAnimStateCSGO )
	{
		contract_assert( ( nSequence == 0 ) && "Warning: Player attempted to set non-zero default sequence.\n" );
		BaseClass::SetSequence_Impl( 0 );
	}
	else
	{
		BaseClass::SetSequence_Impl( nSequence );
	}	
}

void CCSRagdoll::CreateCSRagdoll()
{
	// First, initialize all our data. If we have the player's entity on our client,
	// then we can make ourselves start out exactly where the player is.
	CCSPlayer *pPlayer = entity_cast<CCSPlayer>( m_hPlayer.Get() );

	//	DevMsg( "Ragdoll %d player %d (s:%d) %s\n", entindex(), m_hPlayer.GetEntryIndex(), m_hPlayer.GetSerialNumber(), pPlayer ? " ok" : " unresolved" ); // replay

	ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( pPlayer );

	// mark this to prevent model changes from overwriting the death sequence with the server sequence
	SetReceivedSequence();

	// if we're playing a replay, only add a glow to ourselves
	DestroyGlowObject();

	if ( g_HltvReplaySystem.GetHltvReplayDelay() && pPlayer && engine && spec_replay_outline.GetInt() )
	{
		if ( pPlayer->entindex() == g_HltvReplaySystem.GetPrimaryVictimEntIndex() )
		{
			float gb = ( spec_replay_outline.GetInt() == 2 ) ? 0.375f : 1.0f;
			m_nGlowObjectHandle = GlowObjectManager().RegisterGlowObject( this, Vector( 1, gb, gb ), 0.8f, true, false, GLOW_FOR_ALL_SPLIT_SCREEN_SLOTS );
			SetRenderColor( 255, 0, 0 );
		}						
	}

	if ( pPlayer && !pPlayer->IsDormant() )
	{
		// move my current model instance to the ragdoll's so decals are preserved.
		pPlayer->SnatchModelInstance(this);
		// copy bodygroup state
		SetBody( pPlayer->GetBody() );
	
		VarMapping_t *varMap = GetVarMapping();

		// Copy all the interpolated vars from the player entity.
		// The entity uses the interpolated history to get bone velocity.
		bool bRemotePlayer = (pPlayer != CBasePlayer::GetLocalPlayer() );			
		if ( bRemotePlayer )
		{
			Interp_Copy( pPlayer );

			SetAbsAngles( QAngle( 0, m_flAbsYaw, 0 ) );
			GetRotationInterpolator().Reset( gpGlobals->curtime );

			m_flAnimTime = pPlayer->m_flAnimTime;
			SetSequence( pPlayer->GetSequence() );
		}
		else
		{
			// This is the local player, so set them in a default
			// pose and slam their velocity, angles and origin
			SetAbsOrigin( m_vecRagdollOrigin );
			
			SetAbsAngles( QAngle( 0, m_flAbsYaw, 0 ) );
			
			SetAbsVelocity( m_vecRagdollVelocity );
		}
		
		// in addition to base cycle, duplicate overlay layers and pose params onto the ragdoll, 
		// so the starting pose is as accurate as possible.

		SetCycle( pPlayer->GetCycle() );

		for ( int i=0; i<MAXSTUDIOPOSEPARAM; i++ )
		{
			//Msg( "Setting pose param %i to %.2f\n", i, pPlayer->GetPoseParameter( i ) );
			SetPoseParameter( i, pPlayer->GetPoseParameter( i ) );
		}

		CBaseAnimatingOverlay *pPlayerOverlay = pPlayer->GetBaseAnimatingOverlay();
		CBaseAnimatingOverlay *pRagdollOverlay = GetBaseAnimatingOverlay();
		if ( pPlayerOverlay )
		{
			int layerCount = pPlayerOverlay->GetNumAnimOverlays();
			pRagdollOverlay->SetNumAnimOverlays(layerCount);
			for( int layerIndex = 0; layerIndex < layerCount; ++layerIndex )
			{
				CAnimationLayer *playerLayer = pPlayerOverlay->GetAnimOverlay(layerIndex);
				CAnimationLayer *ragdollLayer = pRagdollOverlay->GetAnimOverlay(layerIndex);
				if( playerLayer && ragdollLayer )
				{
					ragdollLayer->SetCycle( playerLayer->GetCycle() );
					ragdollLayer->SetOrder( playerLayer->GetOrder() );
					ragdollLayer->SetSequence( playerLayer->GetSequence() );
					ragdollLayer->SetWeight( playerLayer->GetWeight() );
				}
			}
		}

		m_flPlaybackRate = pPlayer->GetPlaybackRate();

		if ( !bRemotePlayer )
		{
			Interp_Reset( varMap );
		}

		CopySequenceTransitions( pPlayer );
		
		if ( pPlayer->m_bUseNewAnimstate )
			AttachWearableGibsFromPlayer( pPlayer );
			//pPlayer->CreateBoneAttachmentsFromWearables( this );

		pPlayer->MoveBoneAttachments( this );
	}
	else
	{
		// overwrite network origin so later interpolation will
		// use this position
		SetNetworkOrigin( m_vecRagdollOrigin );

		SetAbsOrigin( m_vecRagdollOrigin );
		SetAbsVelocity( m_vecRagdollVelocity );

		Interp_Reset( GetVarMapping() );
	}

	bool bDissolveEntity = true;
	// Turn it into a ragdoll.
	if ( cl_ragdoll_physics_enable.GetInt() )
	{
		bool bRemoveCachedBonesAfterUse = g_HltvReplaySystem.GetHltvReplayDelay() == 0; // when we are not replaying, just reuse the bone cache once
		CachedRagdollBones_t *pCachedRagdoll = g_HltvReplaySystem.GetCachedRagdollBones( entindex(), bRemoveCachedBonesAfterUse );
		if ( pPlayer )
		{
			bDissolveEntity = false;
			// Make us a ragdoll..
			m_bClientSideRagdoll = true;
			Vector vRagdollOrigin = GetAbsOrigin(), vPlayerOrigin = pPlayer->GetAbsOrigin();

			matrix3x4a_t currentBones[ MAXSTUDIOBONES ];
			const float boneDt = 0.05f;
		
			bool bleedOut = false;

			if( cl_violent_ragdolls.GetBool() )
				bleedOut = ( pPlayer ? !pPlayer->m_bKilledByTaser : true );

			if ( pCachedRagdoll && pCachedRagdoll->nBones == GetModelPtr()->numbones() )
			{
				const matrix3x4a_t *pCachedBones = pCachedRagdoll->GetBones();
				//DevMsg( "Reusing bones of ragdoll %d\n", entindex() );
				InitAsClientRagdoll( pCachedBones, pCachedBones, pCachedBones, boneDt, bleedOut );
				if ( m_pRagdoll )
				{
					if ( m_pRagdoll->RagdollBoneCount() == pCachedRagdoll->nBodyParts )
					{
						matrix3x4a_t *pCachedTransforms = pCachedRagdoll->GetBodyParts();
						for ( int i = 0; i < pCachedRagdoll->nBodyParts; ++i )
						{
							IPhysicsObject *pObj = m_pRagdoll->RagdollPhysicsObject( i );
							const matrix3x4a_t &cachedMatrix = pCachedTransforms[ i ];
							pObj->SetPositionMatrix( cachedMatrix, true );
						}
					}
					if ( pCachedRagdoll->bAllAsleep )
						m_pRagdoll->PhysForceRagdollToSleep();
				}
			}
			else if ( ( vRagdollOrigin - vPlayerOrigin ).LengthSqr() > Sqr( cl_ragdoll_workaround_threshold.GetFloat() ) )  // ragdoll origin is set from the player's origin on server. If they aren't the same, it means we haven't seen the player in a while.
			{
				// The player isn't even visible right now, so we don't need to run the complicated and hacky logic to make ragdoll transition seamless. That logic would teleport the ragdoll to the last known position of the now-dormant player

				SetupBones( currentBones, MAXSTUDIOBONES, BONE_USED_BY_ANYTHING, gpGlobals->curtime );
				// memcpy( boneDelta0, m_CachedBoneData.Base(), sizeof( matrix3x4a_t ) * m_CachedBoneData.Count() );
				InitAsClientRagdoll( currentBones, currentBones, currentBones, boneDt, bleedOut );
			}
			else
			{
				matrix3x4a_t boneDelta0[ MAXSTUDIOBONES ];
				matrix3x4a_t boneDelta1[ MAXSTUDIOBONES ];
				// use death pose and death frame differently for new animstate player
				if ( pPlayer->m_bUseNewAnimstate )
				{
					GetRagdollInitBoneArraysYawMode( boneDelta0, boneDelta1, currentBones, boneDt );
				}
				else
				{
					// We used to get these values from the local player object when he ragdolled, but he was some bad values when using prediction.
					// It ends up that just getting the bone array values for this ragdoll works best for both the local and remote players.
					ConVarRef cl_ragdoll_crumple( "cl_ragdoll_crumple" );
					if ( cl_ragdoll_crumple.GetBool() )
					{
						BaseClass::GetRagdollInitBoneArrays_Impl( boneDelta0, boneDelta1, currentBones, boneDt );
					}
					else
					{
						GetRagdollInitBoneArrays( boneDelta0, boneDelta1, currentBones, boneDt );
					}
				}

				//Vector vResultOrigin = GetAbsOrigin();

				//Msg( "CCSRagdoll::CreateCSRagdoll at {%.1f,%.1f,%.1f}, player at {%.1f,%.1f,%.1f}, spawning at {%.1f,%.1f,%.1f}\n", vRagdollOrigin.x, vRagdollOrigin.y, vRagdollOrigin.z, vPlayerOrigin.x, vPlayerOrigin.y, vPlayerOrigin.z, vResultOrigin.x, vResultOrigin.y, vResultOrigin.z );

				InitAsClientRagdoll( boneDelta0, boneDelta1, currentBones, boneDt, bleedOut );
			}
		}
		else if ( pCachedRagdoll )
		{
			// there's no player entity anymore, but we're in replay or just after replay - and we have enough information to recreate this ragdoll, cached off
			bDissolveEntity = false;
			// Make us a ragdoll..
			m_bClientSideRagdoll = true;
			const matrix3x4a_t *pCachedBones = pCachedRagdoll->GetBones();
			InitAsClientRagdoll( pCachedBones, pCachedBones, pCachedBones, 0.05f, false ); // here, we can recreate the ragdoll... but we lost our wearables :(
			if ( m_pRagdoll && pCachedRagdoll->bAllAsleep )
				m_pRagdoll->PhysForceRagdollToSleep();
		}
		if ( bRemoveCachedBonesAfterUse )
			g_HltvReplaySystem.FreeCachedRagdollBones( pCachedRagdoll );
	}
	
	if ( bDissolveEntity )
	{
		SetRenderMode( kRenderTransTexture );
		SetRenderFX( kRenderFxFadeOut, gpGlobals->curtime, g_flDieTranslucentTime );
	}

	m_bInitialized = true;
}

void CCSRagdoll::SetRagdollClientSideAddon( uint32 uiAddonMask )
{
	/* Removed for partner depot */
	if ( ( uiAddonMask & ADDON_CLIENTSIDE_ASSASSINATION_TARGET ) && !m_hAssassinationTargetAddon.Get() )
	{
		CBreakableProp *pEnt = NewEntity< CBreakableProp >(  );
		pEnt->InitializeAsClientEntity( g_ClientSideAddons[ 2 ].m_pModelName, false );
		CCSPlayer *pPlayer = entity_cast<CCSPlayer>( m_hPlayer.Get() );
		if ( pPlayer )
		{
			// Create the mask
			int nAttachIndex = LookupAttachment( "facemask" );
			pEnt->SetParent( this, nAttachIndex );
			pEnt->SetLocalOrigin( Vector( 0, 0, 0 ) );
			pEnt->SetLocalAngles( QAngle( 0, 0, 0 ) );
			pEnt->SetUseParentLightingOrigin( true );
			pEnt->SetSolid( SOLID_NONE );
			pEnt->RemoveEFlags( EFL_USE_PARTITION_WHEN_NOT_SOLID );
			m_hAssassinationTargetAddon.Set( pEnt );
		}
	}

	if ( !( uiAddonMask & ADDON_CLIENTSIDE_ASSASSINATION_TARGET ) && m_hAssassinationTargetAddon.Get() )
	{
		m_hAssassinationTargetAddon->Release();
		m_hAssassinationTargetAddon.Term();
	}
}

void CCSRagdoll::OnDataChanged_Impl( DataUpdateType_t type )
{
	if ( type == DATA_UPDATE_CREATED )
	{
		AddDataChangeEvent( this, DATA_UPDATE_POST_UPDATE, nullptr );
		return;
	}
	
	DataUpdateType_t typeForBaseClass = ( type == DATA_UPDATE_POST_UPDATE ) ? DATA_UPDATE_CREATED : type;
	BaseClass::OnDataChanged_Impl( typeForBaseClass );

	if ( type == DATA_UPDATE_POST_UPDATE )
	{
		if ( g_RagdollLVManager.IsLowViolence() )
		{
			CreateLowViolenceRagdoll();
		}
		else
		{
			CreateCSRagdoll();
		}
	}
	else 
	{
		if ( !cl_ragdoll_physics_enable.GetInt() )
		{
			// Don't let it set us back to a ragdoll with data from the server.
			m_bClientSideRagdoll = false;
		}
	}
}

CRagdoll* CCSRagdoll::GetIRagdoll() const
{
	return m_pRagdoll;
}

//-----------------------------------------------------------------------------
// Purpose: Called when the player toggles nightvision
// Input  : *pData - the int value of the nightvision state
//			*pStruct - the player
//			*pOut - 
//-----------------------------------------------------------------------------
void RecvProxy_NightVision( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	CCSPlayer *pPlayerData = (CCSPlayer * ) pStruct;

	bool bNightVisionOn = ( pData->m_Value.m_Int > 0 );
	
	if ( pPlayerData->m_bNightVisionOn != bNightVisionOn )
	{
		if ( bNightVisionOn )
			 pPlayerData->m_flNightVisionAlpha = 1;
	}

	pPlayerData->m_bNightVisionOn = bNightVisionOn;
}

void RecvProxy_FlashTime( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	CCSPlayer *pPlayerData = (CCSPlayer * ) pStruct;
	pPlayerData->m_bFlashBuildUp = false;

	float flNewFlashDuration = pData->m_Value.m_Float;
	if ( flNewFlashDuration == 0.0f )
	{
		// Disable flashbang effect
		pPlayerData->m_flFlashScreenshotAlpha = 0.0f;
		pPlayerData->m_flFlashOverlayAlpha = 0.0f;
		pPlayerData->m_bFlashBuildUp = false;
		pPlayerData->m_bFlashScreenshotHasBeenGrabbed = false;
		pPlayerData->m_flFlashDuration = 0.0f;
		pPlayerData->m_flFlashBangTime = 0.0f;
		pPlayerData->m_bFlashDspHasBeenCleared = false;
	
		CCSPlayer *pLocalCSPlayer = CCSPlayer::GetLocalCSPlayer();
		if (pLocalCSPlayer)
		{
			pLocalCSPlayer->m_bFlashDspHasBeenCleared = false;
		}
		return;
	}

	// If local player is spectating in mode other than first-person, reduce effect duration by half
	CCSPlayer *pLocalPlayer = CCSPlayer::GetLocalCSPlayer();
	if ( pLocalPlayer && pLocalPlayer->GetObserverMode() != OBS_MODE_NONE && pLocalPlayer->GetObserverMode() != OBS_MODE_IN_EYE )
	{
		flNewFlashDuration *= 0.5f;
	}

	if ( pLocalPlayer && pLocalPlayer->GetObserverMode() != OBS_MODE_NONE && 
		 flNewFlashDuration > 0.0f && pPlayerData->m_flFlashDuration == flNewFlashDuration )
	{
		// Ignore this update. This is a resend from the server triggered by the spectator changing target.
		return;
	}

	if ( !pPlayerData->IsFlashBangActive() && flNewFlashDuration > 0.0f )
	{
		// reset flash alpha to start of effect build-up
		pPlayerData->m_flFlashScreenshotAlpha = 1.0f;
		pPlayerData->m_flFlashOverlayAlpha = 1.0f;
		pPlayerData->m_bFlashBuildUp = true;
		pPlayerData->m_bFlashScreenshotHasBeenGrabbed = false;
	}

	pPlayerData->m_flFlashDuration = flNewFlashDuration;
	pPlayerData->m_flFlashBangTime = gpGlobals->curtime + pPlayerData->m_flFlashDuration;
	pPlayerData->m_bFlashDspHasBeenCleared = false;
	
	CCSPlayer *pLocalCSPlayer = CCSPlayer::GetLocalCSPlayer();
	if (pLocalCSPlayer)
	{
		pLocalCSPlayer->m_bFlashDspHasBeenCleared = false;
	}
}

void CCSPlayer::SetRenderAlpha( byte a )
{
	/* Removed for partner depot */
	BaseClass::SetRenderAlpha( a );
}

void CCSPlayer::SetRenderMode( RenderMode_t nRenderMode, bool bForceUpdate )
{
	/* Removed for partner depot */
	BaseClass::SetRenderMode( nRenderMode, bForceUpdate );
}

void CCSPlayer::UpdateFlashBangEffect( void )
{
	if ( ( m_flFlashBangTime < gpGlobals->curtime ) || ( m_flFlashMaxAlpha <= 0.0f ) )
	{
		// FlashBang is inactive
		m_flFlashScreenshotAlpha = 0.0f;
		m_flFlashOverlayAlpha = 0.0f;
		return;
	}

	static const float FLASH_BUILD_UP_PER_FRAME = 45.0f;
	static const float FLASH_BUILD_UP_DURATION = ( 255.0f / FLASH_BUILD_UP_PER_FRAME ) * ( 1.0f / 60.0f );

	float flFlashTimeElapsed = GetFlashTimeElapsed();

	if ( m_bFlashBuildUp )
	{
		// build up
		m_flFlashScreenshotAlpha = Clamp( ( flFlashTimeElapsed / FLASH_BUILD_UP_DURATION ) * m_flFlashMaxAlpha.Get(), 0.0f, m_flFlashMaxAlpha.Get() );
		m_flFlashOverlayAlpha = m_flFlashScreenshotAlpha;

		if ( flFlashTimeElapsed >= FLASH_BUILD_UP_DURATION )
		{
			m_bFlashBuildUp = false;
		}
	}
	else
	{
		// cool down
		float flFlashTimeLeft = m_flFlashBangTime - gpGlobals->curtime;
		m_flFlashScreenshotAlpha = ( m_flFlashMaxAlpha * flFlashTimeLeft ) / m_flFlashDuration;
		m_flFlashScreenshotAlpha = Clamp( m_flFlashScreenshotAlpha, 0.0f, m_flFlashMaxAlpha.Get() );

		float flAlphaPercentage = 1.0f;
		const float certainBlindnessTimeThresh = 3.0f; // yes this is a magic number, necessary to match CS/CZ flashbang effectiveness cause the rendering system is completely different.

		if (flFlashTimeLeft > certainBlindnessTimeThresh)
		{
			// if we still have enough time of blindness left, make sure the player can't see anything yet.
			flAlphaPercentage = 1.0f;
		}
		else
		{
			// blindness effects shorter than 'certainBlindness`TimeThresh' will start off at less than 255 alpha.
			flAlphaPercentage = flFlashTimeLeft / certainBlindnessTimeThresh;

			// reduce alpha level quicker with dx 8 support and higher to compensate
			// for having the burn-in effect.
			flAlphaPercentage *= flAlphaPercentage;
		}

		m_flFlashOverlayAlpha = flAlphaPercentage *= m_flFlashMaxAlpha; // scale a [0..1) value to a [0..MaxAlpha] value for the alpha.

		// make sure the alpha is in the range of [0..MaxAlpha]
		m_flFlashOverlayAlpha = Max( m_flFlashOverlayAlpha, 0.0f );
		m_flFlashOverlayAlpha = Min( m_flFlashOverlayAlpha, m_flFlashMaxAlpha.Get());
	}
}

void RecvProxy_HasDefuser( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	CCSPlayer *pPlayerData = (CCSPlayer * )pStruct;

	if (pPlayerData == nullptr )
	{
		return;
	}

	bool drawIcon = false;

	if (pData->m_Value.m_Int == 0 )
	{
		pPlayerData->RemoveDefuser();
	}
	else
	{
		if (pPlayerData->HasDefuser() == false )
		{
			drawIcon = true;
		}
		pPlayerData->GiveDefuser();

		if ( drawIcon )
			pPlayerData->DisplayInventory( true );
	}
}

void CCSPlayer::RecvProxy_CycleLatch( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	// This receive proxy looks to see if the server's value is close enough to what we think it should
	// be.  We've been running the same code; this is an error correction for changes we didn't simulate
	// while they were out of PVS.
	CCSPlayer *pPlayer = (CCSPlayer * )pStruct;
	if( CBasePlayer::IsLocalPlayer( pPlayer ) )
		return; // Don't need to fixup ourselves.  

	float incomingCycle = (float )(pData->m_Value.m_Int) / 16; // Came in as 4 bit fixed point
	float currentCycle = pPlayer->GetCycle();
	bool closeEnough = fabs(currentCycle - incomingCycle ) < CycleLatchTolerance;
	if( fabs(currentCycle - incomingCycle ) > (1 - CycleLatchTolerance) )
	{
		closeEnough = true;// Handle wrapping around 1->0
	}

	if( !closeEnough )
	{
		// Server disagrees too greatly.  Correct our value.
		if ( pPlayer && pPlayer->GetTeam() )
		{
			DevMsg( 2, "%s %s(%d): Cycle latch wants to correct %.2f in to %.2f.\n",
				pPlayer->GetTeam()->Get_Name(), pPlayer->GetPlayerName(), pPlayer->entindex(), currentCycle, incomingCycle );
		}
		pPlayer->SetServerIntendedCycle( incomingCycle );
	}
}

bool CCSPlayer::ShouldRegenerateOriginFromCellBits_Impl() const
{
	return false;
}

bool __MsgFunc_ItemDrop( const ks::net::CCSUsrMsg_ItemDrop &msg )
{
	return true;	
}
USER_MESSAGE_REGISTER( ItemDrop );

bool __MsgFunc_ReloadEffect( const ks::net::CCSUsrMsg_ReloadEffect &msg )
{
	int iPlayer = msg.entidx;
	int iActAnimID = msg.actanim.has_value() ? msg.actanim : ACT_VM_RELOAD;

	Vector origin;
	Vector *pOrigin = nullptr;
	if ( msg.origin_x.has_value() )
	{
		origin.x = msg.origin_x;
		origin.y = msg.origin_y;
		origin.z = msg.origin_z;
		pOrigin = &origin;
	}

	CCSPlayer *pPlayer = entity_cast<CCSPlayer>( CBaseEntity::Instance( iPlayer ) );
	if ( pPlayer )
		pPlayer->PlayReloadEffect( iActAnimID, pOrigin );

	return true;	
}
USER_MESSAGE_REGISTER( ReloadEffect );

IMPLEMENT_REFLECT_TABLE_IN( CCSPlayer, DT_CSLocalPlayerExclusive );

IMPLEMENT_REFLECT_TABLE_IN( CCSPlayer, DT_CSNonLocalPlayerExclusive );

IMPLEMENT_REFLECT_CLIENTCLASS( CCSPlayer, DT_CSPlayer, CCSPlayer )

bool CCSPlayer::s_bPlayingFreezeCamSound = false;

CCSPlayer::CCSPlayer() : 
	m_iv_angEyeAngles( "CCSPlayer::m_iv_angEyeAngles" ),
	m_GlowObject( this, Vector( 1.0f, 1.0f, 1.0f ), 0.0f, false, false ),
	m_bIsSpecFollowingGrenade( false )
{

	m_bMaintainSequenceTransitions = false; // disabled for perf - animstate takes care of carefully blending only the layers that need it

	m_PlayerAnimState = CreatePlayerAnimState( this, this, LEGANIM_9WAY, true );
	
	//the new animstate needs to live side-by-side with the old animstate for a while so it can be hot swappable
	m_PlayerAnimStateCSGO = CreateCSGOPlayerAnimstate( this );

	m_bCanMoveDuringFreezePeriod = false;

	m_flThirdpersonRecoil = 0;

	m_angEyeAngles.Init();

	AddVar( &m_angEyeAngles, &m_iv_angEyeAngles, LATCH_SIMULATION_VAR );

	// Remove interpolation of variables we have excluded from send table
	// HACK: m_angRotation is private in CBaseEntity but it's accessible via GetLocalAngles()
	RemoveVar( const_cast<QAngle*>(&GetLocalAngles()) );  	// == RemoveVar( &m_angRotation );

	m_bAddonModelsAreOutOfDate = false;
	m_iLastAddonBits = m_iAddonBits = 0;
	m_iLastPrimaryAddon = m_iLastSecondaryAddon = WEAPON_NONE;
	m_iProgressBarDuration = 0;
	m_flProgressBarStartTime = 0.0f;
	m_ArmorValue = 0;
	m_bHasHelmet = false;
	m_bHasHeavyArmor = false;
	m_iIDEntIndex = 0;
	m_delayTargetIDTimer.Reset();
	m_iOldIDEntIndex = 0;
	m_holdTargetIDTimer.Reset();
	m_iDirection = 0;
	m_bIsBuyMenuOpen = false;
	m_flNextGuardianTooFarWarning = 0;

	m_flLastFiredWeaponTime = -1;

	m_nQuestProgressReason = QuestProgress::QUEST_NONINITIALIZED;

	m_unCurrentEquipmentValue = 0;
	m_unRoundStartEquipmentValue = 0;
	m_unFreezetimeEndEquipmentValue = 0;

	m_hC4AddonLED = nullptr;
	m_hC4WeaponLED = nullptr;

	m_hOldGrenadeObserverTarget = nullptr;

	m_Activity = ACT_IDLE;

	m_pFlashlightBeam = nullptr;
	m_fNextThinkPushAway = 0.0f;
	m_fNextGlowCheckUpdate = 0.0f;
	m_fNextGlowCheckInterval = GLOWUPDATE_DEFAULT_THINK_INTERVAL;

	m_fGlowAlpha = 1.0f;
	m_fGlowAlphaTarget = 1.0f;
	m_fGlowAlphaUpdateTime = -1.0f;
	m_fGlowAlphaTargetTime = -1.0f;

	m_bFreezeCamFlashlightActive = false;

	m_serverIntendedCycle = -1.0f;

	view->SetScreenOverlayMaterial( nullptr );

	m_iTargetedWeaponEntIndex = 0;

	m_vecFreezeFrameEnd = Vector( 0, 0, 0 );
	m_flFreezeFrameTilt = 0;
	m_vecFreezeFrameAnglesStart = QAngle( 0, 0, 0 );
	m_bFreezeFrameCloseOnKiller = false;
	m_nFreezeFrameShiftSideDist = 0;

	m_bOldIsScoped = false;

	m_fImmuneToGunGameDamageTimeLast = 0;

	m_previousPlayerState = STATE_DORMANT;

	m_duckUntilOnGround = false;

	// set all matchstats values to -1 on the client to identify new stats that don't
	// exist in demos
	memset( m_iMatchStats_Kills, -1, sizeof(m_iMatchStats_Kills) );		
	memset( m_iMatchStats_Damage, -1, sizeof(m_iMatchStats_Damage) );	 
	memset( m_iMatchStats_EquipmentValue, -1, sizeof(m_iMatchStats_EquipmentValue) );	 
	memset( m_iMatchStats_MoneySaved, -1, sizeof(m_iMatchStats_MoneySaved) );	
	memset( m_iMatchStats_KillReward, -1, sizeof(m_iMatchStats_KillReward) );	 	
	memset( m_iMatchStats_LiveTime, -1, sizeof(m_iMatchStats_LiveTime) );	 
	memset( m_iMatchStats_Deaths, -1, sizeof(m_iMatchStats_Deaths) );		
	memset( m_iMatchStats_Assists, -1, sizeof(m_iMatchStats_Assists) );		
	memset( m_iMatchStats_HeadShotKills, -1, sizeof(m_iMatchStats_HeadShotKills) );	
	memset( m_iMatchStats_Objective, -1, sizeof(m_iMatchStats_Objective) );		
	memset( m_iMatchStats_CashEarned, -1, sizeof(m_iMatchStats_CashEarned) );	
	memset( m_iMatchStats_UtilityDamage, -1, sizeof( m_iMatchStats_UtilityDamage ) );
	memset( m_iMatchStats_EnemiesFlashed, -1, sizeof( m_iMatchStats_EnemiesFlashed ) );

	//=============================================================================
	// HPE_BEGIN:
	// [dwenger] Added for auto-buy functionality
	//=============================================================================
	m_bShouldAutobuyNow = false;
	m_bShouldAutobuyDMWeapons = false;
	ListenForGameEvent( "round_freeze_end" );
	//=============================================================================
	// HPE_END
	//=============================================================================

	ListenForGameEvent( "ggtr_player_levelup" );
	ListenForGameEvent( "ggprogressive_player_levelup" );
	ListenForGameEvent( "gg_player_impending_upgrade" );
	ListenForGameEvent( "gg_killed_enemy" );
	ListenForGameEvent( "gg_final_weapon_achieved" );
	ListenForGameEvent( "gg_bonus_grenade_achieved" );
	ListenForGameEvent( "gg_reset_round_start_sounds" );
	ListenForGameEvent( "gg_leader" );
	ListenForGameEvent( "gg_team_leader" );
	ListenForGameEvent( "round_start" );
	ListenForGameEvent( "round_end" );
	ListenForGameEvent( "round_officially_ended" );
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "player_spawn" );
	ListenForGameEvent( "item_pickup" );
	ListenForGameEvent( "ammo_pickup" );
	ListenForGameEvent( "defuser_pickup" );
	ListenForGameEvent( "player_given_c4" );

	ListenForGameEvent( "tr_mark_complete" );
	ListenForGameEvent( "tr_mark_best_time" );

	ListenForGameEvent( "cs_pre_restart" );
	ListenForGameEvent( "weapon_fire" );
	
	ListenForGameEvent( "bot_takeover" );
	ListenForGameEvent( "spec_target_updated" );

	ListenForGameEvent( "add_bullet_hit_marker" );
	ListenForGameEvent( "assassination_target_killed" );

	//m_isCurrentGunGameLeader = false;
	//m_isCurrentGunGameTeamLeader = false;
	m_nextTaserShakeTime = 0.0f;
	m_firstTaserShakeTime= 0.0f;
	m_bKilledByTaser = false;

	m_iMoveState = MOVESTATE_IDLE;

	m_flFlashScreenshotAlpha = 0.0f;
	m_flFlashOverlayAlpha = 0.0f;
	m_bFlashBuildUp = false;
	m_bFlashScreenshotHasBeenGrabbed = false;
	m_bFlashDspHasBeenCleared = true;

	m_bPlayingHostageCarrySound = false;

	m_flLastSmokeOverlayAlpha = 0.0f;
	m_fMolotovUseTime = 0.0f;
	m_fMolotovDamageTime = 0.0f;

	m_vecLastMuzzleFlashPos = Vector(0,0,0);
	m_angLastMuzzleFlashAngle = QAngle(0,0,0);

	m_flHealthFadeValue = 100.0f;
	m_flHealthFadeAlpha = 0.0f;

	SetCurrentMusic( CSMUSIC_NONE );
	m_flMusicRoundStartTime = 0.0;
	m_vecObserverInterpolateOffset = vec3_origin;
	m_bObserverInterpolationNeedsDeferredSetup = false;
	m_flObsInterp_PathLength = 0.0f;
	m_obsInterpState = OBSERVER_INTERP_NONE;
	m_qObsInterp_OrientationStart = m_qObsInterp_OrientationTravelDir = Quaternion( 0, 0, 0, 0 );

	// This code allowed us to measure discrepency between client and server bullet hits.
	// It became obsolete when we started using a separate seed for client and server
	// to eliminate 'rage' hacks.
	//
	m_ui8ClientServerHitDifference = 0;

	m_flNextMagDropTime = 0;
	m_nLastMagDropAttachmentIndex = -1;

	m_boneSnapshots[BONESNAPSHOT_UPPER_BODY].Init( this );
	m_boneSnapshots[BONESNAPSHOT_UPPER_BODY].SetWeightListName( "snapshot_weights_upperbody" );
	
	m_boneSnapshots[BONESNAPSHOT_ENTIRE_BODY].Init( this );
	m_boneSnapshots[BONESNAPSHOT_ENTIRE_BODY].AddSubordinate( &m_boneSnapshots[BONESNAPSHOT_UPPER_BODY] );
	m_boneSnapshots[BONESNAPSHOT_ENTIRE_BODY].SetWeightListName( "snapshot_weights_all" );

	m_nClipPlaneProximityLimitAttachmentIndex = -1;

	m_flLastSpawnTimeIndex = 0;

	m_vecLastAliveLocalVelocity.Init();

	m_fRenderingClipPlane[0] = 0.0f;
	m_fRenderingClipPlane[1] = 0.0f;
	m_fRenderingClipPlane[2] = 0.0f;
	m_fRenderingClipPlane[3] = 0.0f;
	m_nLastClipPlaneSetupFrame = 0;
	m_vecLastClipCameraPos.Init();
	m_vecLastClipCameraForward.Init();
	m_bClipHitStaticWorld = false;
	m_bCachedPlaneIsValid = false;
	m_pClippingWeaponWorldModel = nullptr;

	m_vecLastContactShadowTraceOriginLeft = vec3_origin;
	m_vecLastContactShadowTraceOriginRight = vec3_origin;
	m_flLastContactShadowGroundHeightLeft = 0;
	m_flLastContactShadowGroundHeightRight = 0;

}


void CCSPlayer::CreateClientEffectModels( void )
{
	if ( !m_hMuzzleFlashShape.Get() )
	{
		CBaseAnimating *pMuzzleFlashShape = NewEntity< CBaseAnimating >(  );
		if ( pMuzzleFlashShape->InitializeAsClientEntity( "models/weapons/w_muzzlefireshape.mdl", false ) )
		{
			pMuzzleFlashShape->AddEffects( EF_NODRAW );
			m_hMuzzleFlashShape.Set( pMuzzleFlashShape );
		}
	}

	if ( !m_hContactShadowLeft.Get() )
	{
		CPlayerFootContactShadow *pContactShadowLeft = NewEntity< CPlayerFootContactShadow >(  );
		if ( pContactShadowLeft->InitializeAsClientEntity( "models/player/contactshadow/contactshadow_leftfoot.mdl", false ) )
		{
			pContactShadowLeft->m_hParentPlayer = this;
			m_hContactShadowLeft.Set( pContactShadowLeft );
			pContactShadowLeft->AddEffects( EF_NODRAW );
			pContactShadowLeft->AddEffects( EF_NOSHADOW );
		}
		else
		{
			pContactShadowLeft->Release();
		}
	}

	if ( !m_hContactShadowRight.Get() )
	{
		CPlayerFootContactShadow *pContactShadowRight = NewEntity< CPlayerFootContactShadow >(  );
		if ( pContactShadowRight->InitializeAsClientEntity( "models/player/contactshadow/contactshadow_rightfoot.mdl", false ) )
		{
			pContactShadowRight->m_hParentPlayer = this;
			m_hContactShadowRight.Set( pContactShadowRight );
			pContactShadowRight->AddEffects( EF_NODRAW );
			pContactShadowRight->AddEffects( EF_NOSHADOW );
		}
		else
		{
			pContactShadowRight->Release();
		}
	}
}

void CCSPlayer::RemoveClientEffectModels( void )
{
	if ( m_hMuzzleFlashShape.Get() )
		UTIL_Remove( m_hMuzzleFlashShape.Get() );
	
	if ( m_hContactShadowLeft.Get() )
		UTIL_Remove( m_hContactShadowLeft.Get() );

	if ( m_hContactShadowRight.Get() )
		UTIL_Remove( m_hContactShadowRight.Get() );
}

CCSPlayer::~CCSPlayer() noexcept
{
	MDLCACHE_CRITICAL_SECTION();

	RemoveAddonModels();

	for ( int hh = 0 ; hh < MAX_SPLITSCREEN_PLAYERS; ++hh )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
		ReleaseFlashlight();
	}

	if ( m_PlayerAnimState )
		m_PlayerAnimState->Release();
	if ( m_PlayerAnimStateCSGO )
		m_PlayerAnimStateCSGO->Release();

	m_freezeCamSpotLightTexture.Shutdown();

	RemoveC4Effect( false );

	UpdateRadioHeadIcon( false );
	RemoveClientEffectModels();
}

bool UTIL_clipwalls_hitvalid( const trace_t &tr )
{
	return ( tr.DidHit() && !tr.Ent<CBaseEntity>()->IsPlayer() && !(tr.surface.flags & SURF_TRANS) );
}

void UTIL_clipwalls_debugline( const trace_t &tr )
{
	if ( tr.DidHit() )
	{
		debugoverlay->AddLineOverlay( tr.startpos, tr.endpos, 255,0,0, false, 0 );
	}
	else
	{
		debugoverlay->AddLineOverlay( tr.startpos, tr.endpos, 0,255,0, false, 0 );
	}
}

ConVar cl_weapon_clip_thinwalls(side_registry(), "cl_weapon_clip_thinwalls", "1", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar cl_weapon_clip_thinwalls_debug(side_registry(), "cl_weapon_clip_thinwalls_debug", "0", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar cl_weapon_clip_thinwalls_lock( side_registry(), "cl_weapon_clip_thinwalls_lock", "0", FCVAR_CHEAT | FCVAR_REPLICATED );
float *	CCSPlayer::GetRenderClipPlane( void )
{
	// Players that are on the other side of thin surfaces like doors poke through.
	// This experimental solution places a clipping plane at the extent of a player's 
	// weapon, to try and keep the renderable part of the player behind thin obstacles 
	// in worst-case situations.

	if ( IsAnimLODflagSet(ANIMLODFLAG_OUTSIDEVIEWFRUSTUM|ANIMLODFLAG_INVISIBLELOCALPLAYER) ||
		!m_bUseNewAnimstate || !cl_weapon_clip_thinwalls.GetBool() || IsDormant() || !ShouldDraw() || GetMoveType() == MOVETYPE_LADDER )
	{
		m_bCachedPlaneIsValid = false;
		return nullptr;
	}

	if ( cl_weapon_clip_thinwalls_lock.GetBool() )
		return m_fRenderingClipPlane;

	if ( m_nLastClipPlaneSetupFrame == gpGlobals->framecount && m_bCachedPlaneIsValid ) // we already computed a plane this frame, it's still good
		return m_fRenderingClipPlane;

	CWeaponCSBase* pActiveWeapon = GetActiveCSWeapon();
	if ( pActiveWeapon )
	{
		CBaseWeaponWorldModel *pWeaponWorldModel = pActiveWeapon->GetWeaponWorldModel();
		if ( pWeaponWorldModel && !pWeaponWorldModel->HasDormantOwner() )
		{

			if ( !pWeaponWorldModel->IsEffectActive( EF_BONEMERGE ) )
			{
				m_bCachedPlaneIsValid = false;
				return nullptr;
			}

			Vector vecEyePosition = EyePosition();

			Vector vecEyeForward;
			Vector vecEyeRight;
			Vector vecEyeUp;
			AngleVectors( EyeAngles(), &vecEyeForward, &vecEyeRight, &vecEyeUp );

			if ( m_bCachedPlaneIsValid )
			{
				// The player is allowed to move a tiny amount relative to the cached plane, so this additional
				// fallback check is to make sure that the cached plane is still never too close to the center of the player
				float flDistFromCachedPlane = DotProduct( vecEyePosition, Vector(m_fRenderingClipPlane[0], m_fRenderingClipPlane[1], m_fRenderingClipPlane[2]) ) - m_fRenderingClipPlane[3];

				// if too close for any reason, invalidate it
				if ( flDistFromCachedPlane < 15 )
					m_bCachedPlaneIsValid = false;
			}
			
			if ( m_bClipHitStaticWorld && // the clipping plane isn't going to change on us, since we built it when we hit the static world, not a door or some other dynamic object
				 m_bCachedPlaneIsValid && 
				 m_pClippingWeaponWorldModel && 
				 m_pClippingWeaponWorldModel == pWeaponWorldModel &&
				 vecEyePosition.DistToSqr( m_vecLastClipCameraPos ) < 2 && 
				 vecEyeForward.DistToSqr( m_vecLastClipCameraForward ) < 0.0005f )
			{
				return m_fRenderingClipPlane; // the position, angle, and weapon we used to recently compute the plane are still valid and close enough to re-use.
			}

			m_pClippingWeaponWorldModel = pWeaponWorldModel;
			m_vecLastClipCameraPos = vecEyePosition;
			m_vecLastClipCameraForward = vecEyeForward;

			CSWeaponType wepType = pActiveWeapon->GetWeaponType();

			QAngle angMuzzleAngle;
			Vector vecWeaponMuzzle;
			if ( pWeaponWorldModel->IsVisible() && wepType != WEAPONTYPE_KNIFE && wepType < WEAPONTYPE_C4 )
			{
				int iMuzzleBoneIndex = pWeaponWorldModel->GetMuzzleBoneIndex();
				if ( iMuzzleBoneIndex < 0 )
				{
					m_bCachedPlaneIsValid = false;
					return nullptr;
				}

				CStudioHdr *pHdr = pWeaponWorldModel->GetModelPtr();
				if ( pHdr )
				{
					int nRightHandWepBoneIndex = LookupBone( "weapon_hand_R" );
					if ( nRightHandWepBoneIndex > 0 && isBoneAvailableForRead( nRightHandWepBoneIndex ) )
					{
						matrix3x4a_t matHand = GetBone( nRightHandWepBoneIndex );
						vecWeaponMuzzle = VectorTransform( pHdr->pBone(iMuzzleBoneIndex)->pos, matHand );
						VectorAngles( matHand.GetForward(), angMuzzleAngle );
					}
					else
					{
						m_bCachedPlaneIsValid = false;
						return nullptr;
					}
				}
				else
				{
					m_bCachedPlaneIsValid = false;
					return nullptr;
				}
			}
			else
			{
				vecWeaponMuzzle = vecEyePosition + (vecEyeForward * 32);
				VectorAngles( vecEyeForward, angMuzzleAngle );
			}
			
			// It's tempting to bail when the muzzle is simply embedded in solid. But this fails in a rather common case:
			// When a player behind a thin door points their weapon through the corner of the door in such a way that the 
			// muzzle would poke into the door frame after having poked through the door.
			//int nMuzzlePointContents = enginetrace->GetPointContents(vecWeaponMuzzle);
			//if ( nMuzzlePointContents & CONTENTS_SOLID )
			//{
			//	return NULL;
			//}
			
			Vector vecEyeToWorldMuzzle = vecWeaponMuzzle - vecEyePosition;
			float flEyeToWorldMuzzleLength = vecEyeToWorldMuzzle.Length();

			if ( flEyeToWorldMuzzleLength > 128 )
			{
				m_bCachedPlaneIsValid = false;
				return nullptr;
			}

			// the weapon is pointing away from the flat eye direction, don't clip
			Vector vecEyeForwardFlat = Vector( vecEyeForward.x, vecEyeForward.y, 0 ).Normalized();
			float flDotEyeToMuzzleByEyeForward = DotProduct( Vector( vecEyeToWorldMuzzle.x, vecEyeToWorldMuzzle.y, 0 ).Normalized(), vecEyeForwardFlat );
			if ( flDotEyeToMuzzleByEyeForward < 0 )
			{
				m_bCachedPlaneIsValid = false;
				return nullptr;
			}

			Vector vecWeaponForward;
			AngleVectors( angMuzzleAngle, &vecWeaponForward );
			Vector vecWeaponRear = vecWeaponMuzzle - vecWeaponForward * flEyeToWorldMuzzleLength;

			vecWeaponMuzzle += vecWeaponForward; // move the muzzle test point forward by 1 unit

			CTraceFilterOmitPlayers traceFilter;
			traceFilter.SetPassEntity( this );

			trace_t tr_StockToMuzzle;
			UTIL_TraceLine( vecWeaponRear, vecWeaponMuzzle, MASK_WEAPONCLIPPING, &traceFilter, &tr_StockToMuzzle );

			if ( UTIL_clipwalls_hitvalid(tr_StockToMuzzle) )
			{
				
				// Something solid, non-player, and non-translucent is in the way of the gun. At this point we check some
				// edge cases to prevent odd special cases, like preventing the weapon from clipping due to narrow objects
				// like signposts, railing, or ladder rungs.

				if ( tr_StockToMuzzle.Ent<CBaseEntity>() )
					m_bClipHitStaticWorld = tr_StockToMuzzle.Ent<CBaseEntity>()->IsWorld();

				bool bClipHitPropDoor = false;
				if ( !m_bClipHitStaticWorld )
				{
					CBasePropDoor *pPropDoor = entity_cast<CBasePropDoor>(tr_StockToMuzzle.Ent<CBaseEntity>());
					if ( pPropDoor )
					{
						bClipHitPropDoor = true;
					}
				}

				// Can the player see the muzzle position from their eye position?
				trace_t tr_EyeToMuzzle;
				UTIL_TraceLine( vecEyePosition, vecWeaponMuzzle, MASK_WEAPONCLIPPING, &traceFilter, &tr_EyeToMuzzle );

				if ( !UTIL_clipwalls_hitvalid(tr_EyeToMuzzle) )
				{
					// The player CAN see the muzzle position from their eye position. Don't clip the weapon.
					if ( cl_weapon_clip_thinwalls_debug.GetBool()  )
					{
						UTIL_clipwalls_debugline( tr_StockToMuzzle );
						UTIL_clipwalls_debugline( tr_EyeToMuzzle );
					}
					m_bCachedPlaneIsValid = false;
					return nullptr;
				}

				// if the weapon direction is wildly different from the eye direction, don't clip
				if ( DotProduct( vecEyeForward, vecWeaponForward ) < 0.3 )
				{
					m_bCachedPlaneIsValid = false;
					return nullptr;
				}

				// Can the player see the muzzle position from a point to the left of their eye position?
				trace_t tr_LeftOfEyeToMuzzle;
				UTIL_TraceLine( vecEyePosition - (vecEyeRight * 16), vecWeaponMuzzle, MASK_WEAPONCLIPPING, &traceFilter, &tr_LeftOfEyeToMuzzle );

				if ( !UTIL_clipwalls_hitvalid(tr_LeftOfEyeToMuzzle) )
				{
					// Yes, don't clip the weapon.
					if ( cl_weapon_clip_thinwalls_debug.GetBool()  )
					{
						UTIL_clipwalls_debugline( tr_StockToMuzzle );
						UTIL_clipwalls_debugline( tr_EyeToMuzzle );
						UTIL_clipwalls_debugline( tr_LeftOfEyeToMuzzle );
					}
					m_bCachedPlaneIsValid = false;
					return nullptr;
				}

				// Can a point to the left of the muzzle see the side of the player's head?
				trace_t tr_LeftOfMuzzleToEye;
				UTIL_TraceLine( vecWeaponMuzzle - (vecEyeRight * 16), vecEyePosition - (vecEyeRight * 4), MASK_WEAPONCLIPPING, &traceFilter, &tr_LeftOfMuzzleToEye );

				if ( !UTIL_clipwalls_hitvalid( tr_LeftOfMuzzleToEye ) )
				{
					// Yes, don't clip the weapon.
					if ( cl_weapon_clip_thinwalls_debug.GetBool() )
					{
						UTIL_clipwalls_debugline( tr_StockToMuzzle );
						UTIL_clipwalls_debugline( tr_EyeToMuzzle );
						UTIL_clipwalls_debugline( tr_LeftOfEyeToMuzzle );
						UTIL_clipwalls_debugline( tr_LeftOfMuzzleToEye );
					}
					m_bCachedPlaneIsValid = false;
					return nullptr;
				}

				// We also want to avoid the situation where a player can see and fire around a corner, but their weapon doesn't appear.
				// If a point well ahead of the player in-line with where they're looking at can see the muzzle, we shouldn't clip.

				trace_t tr_EyeToTarget;
				UTIL_TraceLine( vecEyePosition, vecEyePosition + vecEyeForward * 80, MASK_WEAPONCLIPPING, &traceFilter, &tr_EyeToTarget );

				trace_t tr_TargetToMuzzle;
				UTIL_TraceLine( tr_EyeToTarget.endpos - vecEyeForward, vecWeaponMuzzle, MASK_WEAPONCLIPPING, &traceFilter, &tr_TargetToMuzzle );

				if ( cl_weapon_clip_thinwalls_debug.GetBool()  )
				{
					UTIL_clipwalls_debugline( tr_StockToMuzzle );
					UTIL_clipwalls_debugline( tr_EyeToMuzzle );
					UTIL_clipwalls_debugline( tr_LeftOfEyeToMuzzle );
					UTIL_clipwalls_debugline( tr_LeftOfMuzzleToEye );
					UTIL_clipwalls_debugline( tr_EyeToTarget );
					UTIL_clipwalls_debugline( tr_TargetToMuzzle );
				}

				if ( !UTIL_clipwalls_hitvalid(tr_TargetToMuzzle) )
				{
					// The spot the player is looking at can see the muzzle of the weapon. Don't clip the weapon.
					m_bCachedPlaneIsValid = false;
					return nullptr;
				}
				
				// Should be reasonable to clip the weapon now.
				
				// can't clip in the fast path?
				pWeaponWorldModel->SetAllowFastPath( false );

				if ( m_nClipPlaneProximityLimitAttachmentIndex == -1 )
				{
					m_nClipPlaneProximityLimitAttachmentIndex = -2;
					m_nClipPlaneProximityLimitAttachmentIndex = LookupAttachment( "clip_limit" );
				}
				
				Vector vecEyePosFlat = Vector( vecEyePosition.x, vecEyePosition.y, 0 );
				Vector vecClipPosFlat = Vector( tr_TargetToMuzzle.endpos.x, tr_TargetToMuzzle.endpos.y, 0 );

				Vector vecClipLimit = vecClipPosFlat;
				if ( !bClipHitPropDoor && m_nClipPlaneProximityLimitAttachmentIndex >= 0 )
				{
					GetAttachment( m_nClipPlaneProximityLimitAttachmentIndex, vecClipLimit );

					if ( cl_weapon_clip_thinwalls_debug.GetBool()  )
						debugoverlay->AddBoxOverlay( vecClipLimit, Vector(-1,-1,-1), Vector(1,1,1), QAngle(0,0,0), 255,0,0, 0, 0 );

					vecClipLimit.z = 0;
					if ( vecClipLimit.DistToSqr( vecEyePosFlat ) > vecClipPosFlat.DistToSqr( vecEyePosFlat ) )
					{
						vecClipPosFlat = vecClipLimit;
					}
				}

				Vector vecSurfNormal = tr_StockToMuzzle.plane.normal;
				Vector vecFallBackNormal = -vecEyeForwardFlat;

				if ( abs(vecSurfNormal.z) >= 1 )
				{
					vecSurfNormal = vecFallBackNormal;
				}
				else
				{
					vecSurfNormal.z = 0;
					vecSurfNormal.NormalizeInPlaceSafe( vecFallBackNormal );
				}
				
				float flClipPosDistSqr = (vecClipPosFlat - vecEyePosFlat).LengthSqr();

				if ( flClipPosDistSqr < (16*16) )
				{
					vecClipPosFlat = vecEyePosFlat + (vecClipPosFlat - vecEyePosFlat).Normalized() * 16.0f;
				}

				// build a plane around world pos vecClipPosFlat with local normal vecSurfNormal

				matrix3x4_t matTemp;
				VectorMatrix( vecSurfNormal, matTemp );
				matTemp.SetOrigin( vecClipPosFlat );

				cplane_t planeClipLocal;
				planeClipLocal.normal = Vector(1,0,0);
				planeClipLocal.dist = 0;

				cplane_t planeClipWorld;
				MatrixTransformPlane( matTemp, planeClipLocal, planeClipWorld );

				float flDistFromPlane = DotProduct( vecEyePosFlat, planeClipWorld.normal ) - planeClipWorld.dist;

				// Something is catastrophically wrong for the plane to be this far away.
				if ( flDistFromPlane > 128 )
				{
					contract_assert( false );
					m_bCachedPlaneIsValid = false;
					return nullptr;
				}

				if ( flDistFromPlane < 16.0f )
				{
					planeClipWorld.dist -= (16.0f - flDistFromPlane);
				}

				float flDistFromLimit = DotProduct( vecClipLimit, planeClipWorld.normal ) - planeClipWorld.dist;
				if ( flDistFromLimit < 0 )
				{
					planeClipWorld.dist += flDistFromLimit;
				}

				m_fRenderingClipPlane[0] = planeClipWorld.normal.x;
				m_fRenderingClipPlane[1] = planeClipWorld.normal.y;
				m_fRenderingClipPlane[2] = planeClipWorld.normal.z;
				m_fRenderingClipPlane[3] = planeClipWorld.dist;

				if ( cl_weapon_clip_thinwalls_debug.GetBool()  )
				{
					Vector vecCenter = VPlane( planeClipWorld.normal, planeClipWorld.dist ).SnapPointToPlane( vecEyePosition );

					// draw a grid of the local clip position, projected onto the final clipping plane
					for ( float nLine=0; nLine<1.05f; nLine += 0.1f )
					{
						Vector vecLineStart = Vector( 0, -30, 60 * nLine - 30 );
						Vector vecLineEnd = Vector( 0, 30, 60 * nLine - 30 );

						Vector vecLineStart2 = Vector( 0, 60 * nLine - 30, -30 );
						Vector vecLineEnd2 = Vector( 0, 60 * nLine - 30, 30 );

						QAngle angAngle;
						VectorAngles( planeClipWorld.normal.Normalized(), angAngle );

						VectorRotate( vecLineStart, angAngle, vecLineStart );
						VectorRotate( vecLineEnd, angAngle, vecLineEnd );

						VectorRotate( vecLineStart2, angAngle, vecLineStart2 );
						VectorRotate( vecLineEnd2, angAngle, vecLineEnd2 );

						vecLineStart += vecCenter;
						vecLineEnd += vecCenter;

						vecLineStart2 += vecCenter;
						vecLineEnd2 += vecCenter;

						debugoverlay->AddLineOverlay( vecLineStart, vecLineEnd, 255, 255, 0, false, 0 );
						debugoverlay->AddLineOverlay( vecLineStart2, vecLineEnd2, 255, 255, 0, false, 0 );
					}
				}

				m_nLastClipPlaneSetupFrame = gpGlobals->framecount;

				m_bCachedPlaneIsValid = true;
				return m_fRenderingClipPlane;

			}
			else
			{
				if ( cl_weapon_clip_thinwalls_debug.GetBool()  )
				{
					UTIL_clipwalls_debugline( tr_StockToMuzzle );
				}
				m_bCachedPlaneIsValid = false;
				return nullptr;
			}
		}
	}
	m_bCachedPlaneIsValid = false;
	return nullptr;
}

ConVar thirdperson_lockcamera(side_registry(), "thirdperson_lockcamera", "0", FCVAR_CHEAT | FCVAR_REPLICATED );
Vector CCSPlayer::GetThirdPersonViewPosition_Impl( void )
{
	if ( !thirdperson_lockcamera.GetBool() )
	{
		m_vecThirdPersonViewPositionOverride = BaseClass::GetThirdPersonViewPosition_Impl();
		return m_vecThirdPersonViewPositionOverride;
	}
	return m_vecThirdPersonViewPositionOverride;
}

//=============================================================================
// HPE_BEGIN:
// [dwenger] Added for auto-buy functionality
//=============================================================================
void CCSPlayer::FireGameEvent( IGameEvent *event )
{
	const char *name = event->GetName();
	CBasePlayer *pLocalPlayer = CBasePlayer::GetLocalPlayer();

	int EventUserID = event->GetInt( "userid", -1 );
	//int LocalPlayerID = ( pLocalPlayer != NULL ) ? pLocalPlayer->GetUserID() : -2;
	int PlayerUserID = GetUserID();

	if ( V_strcmp( name, "round_freeze_end" ) == 0 )
	{
		m_bShouldAutobuyNow = false;
		m_bShouldAutobuyDMWeapons = false;
	}
	else if ( V_strcmp( name, "cs_pre_restart" ) == 0 )
	{

		// this is a hack because GetHudPlayer seems to return the previously spectated player instead of the newly spawned 
// 			CCSPlayer *pHudPlayer = this;
// 			if( this->GetTeamNumber() == TEAM_SPECTATOR )
// 			{
// 				pHudPlayer = GetHudPlayer();
// 			}
		CLocalPlayerFilter filter;
		if( CSGameRules()->IsPlayingGunGame() )
		{
			if ( IsLocalPlayer() )
			{
				PlayMusicSelection( filter, CSMUSIC_STARTGG );
			}
		}
		else if( CSGameRules()->IsPlayingCoopMission() )
		{
		}
		else
		{					
			if( ( this->GetTeamNumber() == TEAM_SPECTATOR ) || ( this->IsLocalPlayer() ) )
			{
				PlayMusicSelection(filter, CSMUSIC_START);
			}

			SetCurrentMusic( CSMUSIC_START );
		}
	}
	else if ( (V_strcmp( "bot_takeover", name ) == 0 || V_strcmp( "spec_target_updated", name ) == 0) && PlayerUserID == EventUserID )
	{
		UpdateGlowsForAllPlayers();

		CCSPlayer *pLocalCSPlayer = CCSPlayer::GetLocalCSPlayer();
		if (pLocalCSPlayer)
		{
			// FlashBang effect needs to update it's screenshot
			pLocalCSPlayer->m_bFlashScreenshotHasBeenGrabbed = false;

			//reset smoke alpha
			m_flLastSmokeOverlayAlpha = 0;
			
			if ( pLocalPlayer->GetObserverMode() != OBS_MODE_NONE && pLocalPlayer->GetUserID() == EventUserID )
			{
				CCSPlayer *pFlashBangPlayer = GetHudPlayer();
				if ( pFlashBangPlayer )
				{
					pFlashBangPlayer->m_bFlashScreenshotHasBeenGrabbed = false;
				}
			}
		}
	}
	else if ( V_strcmp( "gg_reset_round_start_sounds", name ) == 0 )
	{
		if ( PlayerUserID == EventUserID )
		{
			// Clear out the queue of round start sound events
			m_StartOfRoundSoundEvents.ClearSounds();
		}
	}
	else if ( V_strcmp( "ggtr_player_levelup", name ) == 0 )
	{
		// commenting all of this out because the level up sound is associated with killing a player instead of actually leveling up
		// playing the ding when it's not associated with killing someone is causing a bunch of confusion and is percieved as a bug
		// in TR mode, we don't need any sound played when you've leveled up at all
		/*
		// Let the local player know he leveled up
		if ( PlayerUserID == EventUserID )
		{
			// Play level-up gun game sound
			CRecipientFilter filter;
			filter.AddRecipient( this );
			//CBaseEntity::EmitSound( filter, entindex(), "GunGameWeapon.LevelUp" );
			m_StartOfRoundSoundEvents.AddSound( this, "GunGameWeapon.LevelUp", 0.10f );

			// Play weapon name voiceover after a delay
//			const char* pWeaponName = event->GetString( "weaponname" );
// 			if ( pWeaponName )
// 			{
// 				char weaponSoundName[64];
// 				V_snprintf( weaponSoundName, 64, "GunGameWeapon.%s", pWeaponName );
// 
// 				m_StartOfRoundSoundEvents.AddSound( this, weaponSoundName, 2.0f );
// 			}
		}
		*/
	}
	else if ( V_strcmp( "ggprogressive_player_levelup", name ) == 0 )
	{
		// Let the local player know he leveled up
		if ( PlayerUserID == EventUserID )
		{
			// Play level-up gun game sound
			CRecipientFilter filter;
			filter.AddRecipient( this );
			CBaseEntity::EmitSound( filter, entindex(), "GunGameWeapon.LevelUp" );
			//CBaseEntity::EmitSound( filter, entindex(), "UI.DeathMatchBonusKill" );		

			// Play weapon name voiceover immediately
//			const char* pWeaponName = event->GetString( "weaponname" );
// 			if ( pWeaponName )
// 			{
// 				char weaponSoundName[64];
// 				V_snprintf( weaponSoundName, 64, "GunGameWeapon.%s", pWeaponName );
// 
// 				EmitSound( weaponSoundName );
// 			}
		}
	}
	else if ( V_strcmp( "gg_player_impending_upgrade", name ) == 0 )
	{
		// Let the local player know a level-up is impending
		if ( PlayerUserID == EventUserID )
		{
			// Play level-up gun game sound
			CRecipientFilter filter;
			filter.AddRecipient( this );
			CBaseEntity::EmitSound( filter, entindex(), "GunGameWeapon.ImpendingLevelUp" );
		}
	}
	else if ( V_strcmp( "gg_killed_enemy", name ) == 0 )
	{
		if ( CSGameRules()->IsPlayingGunGame() )
		{
			FirePerfStatsEvent( PERF_STATS_PLAYER );
			if ( pLocalPlayer && pLocalPlayer->GetUserID() == event->GetInt( "attackerid" ) )
			{
// 				if ( event->GetInt( "dominated" ) == 1 )
// 				{
// 					// Play gun game domination sound
// 					CRecipientFilter filter;
// 					filter.AddRecipient( this );
// 					CBaseEntity::EmitSound( filter, entindex(), "Music.GG_Dominating" );
//				}

				if ( event->GetInt( "revenge" ) == 1 )
				{
					// Play gun game revenge sound
					CRecipientFilter filter;
					filter.AddRecipient( this );
					CBaseEntity::EmitSound( filter, entindex(), "Music.GG_Revenge" );
				}
				if ( event->GetInt( "bonus" ) != 0 )
				{
					CRecipientFilter filter;
					filter.AddRecipient( this );
					CBaseEntity::EmitSound( filter, entindex(), "UI.DeathMatchBonusKill" );
				}
				else if ( CSGameRules()->IsPlayingGunGameDeathmatch() || CSGameRules()->IsPlayingGunGameProgressive() )
				{
					// Play level-up gun game sound because it's a better kill sound than the default one.
					CRecipientFilter filter;
					filter.AddRecipient( this );
					CBaseEntity::EmitSound( filter, entindex(), "GunGameWeapon.ImpendingLevelUp" );
				}
			}
// 			else if ( pLocalPlayer && pLocalPlayer->GetUserID() == event->GetInt( "victimid" ) )
// 			{
// 				if ( event->GetInt( "dominated" ) == 1 )
// 				{
// 					// Play gun game nemesis sound
// 					CRecipientFilter filter;
// 					filter.AddRecipient( this );
// 					CBaseEntity::EmitSound( filter, entindex(), "GunGameWeapon.Nemesis" );
// 				}
// 			}
		}
	}
	else if ( V_strcmp( "gg_final_weapon_achieved", name ) == 0 )
	{
		int nGoldKnifeUserID = event->GetInt( "playerid", -1 );
		if ( CSGameRules()->IsPlayingGunGameProgressive() && nGoldKnifeUserID == pLocalPlayer->GetUserID() )
		{
			// Play an audio cue corresponding to getting the final weapon
			//EmitSound( "GunGameWeapon.AchievedFinalWeapon" );
			GetCenterPrint()->Print( "#SFUI_Notice_Knife_Level_You" );
		}
		else
		{
			CBasePlayer *pGoldKnifeUser = static_cast<CBasePlayer *>( UTIL_PlayerByUserId( nGoldKnifeUserID ) );
			if ( pGoldKnifeUser )
			{
				wchar_t wszLocalized[100];
				wchar_t wszPlayerName[MAX_PLAYER_NAME_LENGTH];
				g_pLocalize->ConvertANSIToUnicode( pGoldKnifeUser->GetPlayerName(), wszPlayerName, sizeof(wszPlayerName) );
				g_pLocalize->ConstructString( wszLocalized, sizeof( wszLocalized ), g_pLocalize->Find( "#SFUI_Notice_Knife_Level" ), 1, wszPlayerName );

				GetCenterPrint()->Print( wszLocalized );
				EmitSound("GunGame.PlayerReachedKnife");
			}
		}
	}
	else if ( V_strcmp( "gg_bonus_grenade_achieved", name ) == 0 )
	{
		if ( CSGameRules()->IsPlayingGunGameTRBomb() )
		{
			if ( PlayerUserID == EventUserID )
			{
				// Play the bonus grenade voiceover after next round start
				m_StartOfRoundSoundEvents.AddSound( this, "GunGameWeapon.AchievedBonusGrenade", 2.0f );
			}
		}
	}
	else if ( V_strcmp( "player_given_c4", name ) == 0 )
	{
		FirePerfStatsEvent( PERF_STATS_PLAYER );
		if ( PlayerUserID == EventUserID )
		{
			// Play the voiceover for receiving the c4
		}
	}
	else if ( V_strcmp( "item_pickup", name ) == 0 )
	{
		FirePerfStatsEvent( PERF_STATS_PLAYER );
		if ( /*V_strcmp( event->GetString( "item" ), "c4" ) == 0 &&*/
			( pLocalPlayer && pLocalPlayer->GetUserID() == EventUserID ) )
		{
			// if we aren't playing the sound on the server, play a "silent" version on the client
			if ( event->GetBool( "silent" ) )
				EmitSound( "Player.PickupWeaponSilent" );
		}
	}
	else if ( V_strcmp( "ammo_pickup", name ) == 0 )
	{
		FirePerfStatsEvent( PERF_STATS_PLAYER );
	}
	else if ( V_strcmp( "gg_leader", name ) == 0 )
	{
		if ( CSGameRules()->IsPlayingGunGameProgressive() || CSGameRules()->IsPlayingGunGameDeathmatch() )
		{	
			if ( GetUserID() == event->GetInt("playerid" ) )
			{
				/*
				if ( !m_isCurrentGunGameLeader )
				{
					if ( this == CBasePlayer::GetLocalPlayer() )
					{
						GetCenterPrint()->Print( "#SFUI_Notice_Gun_Game_Leader" );
					}

					//m_isCurrentGunGameLeader = true;
					//m_isCurrentGunGameTeamLeader = true;
				}
				*/
			}
			else
			{
				//m_isCurrentGunGameLeader = false;
				//m_isCurrentGunGameTeamLeader = false;
			}

			// update the glow so it's up-to-date
			m_fNextGlowCheckUpdate = gpGlobals->curtime;
			m_fNextGlowCheckInterval = 0.1f;
			UpdateGlows();
		}
	}
	else if ( V_strcmp( "gg_team_leader", name ) == 0 )
	{
		if ( CSGameRules()->IsPlayingGunGameProgressive() )
		{

			// update the glow so it's up-to-date
			m_fNextGlowCheckUpdate = gpGlobals->curtime;
			m_fNextGlowCheckInterval = 0.1f;
			UpdateGlows();
		}
	}
	else if ( V_strcmp( "round_start", name ) == 0 )
	{
		//m_isCurrentGunGameLeader = false;
		//m_isCurrentGunGameTeamLeader = false;
		if( IsLocalPlayer( ) && !IsBot( ) )
		{
			ConVarRef round_start_reset_duck( "round_start_reset_duck" );
			round_start_reset_duck.SetValue( true );
			ConVarRef round_start_reset_speed( "round_start_reset_speed" );
			round_start_reset_speed.SetValue( true );	
		}

		UpdateGlowsForAllPlayers();

		// Enable playback of the start of round sound events
		m_StartOfRoundSoundEvents.PlaySounds();

		if ( IsLocalPlayer() && CSGameRules() && CSGameRules()->IsPlayingGunGameDeathmatch() )
			m_bShouldAutobuyDMWeapons = true;

		m_totalHitsOnClient = 0;
		m_isCurrentGunGameTeamLeader = false;
	}
	else if ( V_strcmp( "round_end", name ) == 0 )
	{
		if ( IsLocalPlayer() )
		{
				// This code allowed us to measure discrepency between client and server bullet hits.
				// It became obsolete when we started using a separate seed for client and server
				// to eliminate 'rage' hacks.
				//
			CompareClientServerBulletHits();

			if ( pLocalPlayer->IsAlive() )
				RecordAmmoForRound();
		}
	}
	else if ( V_strcmp( "player_death", name ) == 0 )
	{
		FirePerfStatsEvent( PERF_STATS_PLAYER, 1 ); // don't look ahead: after the player is dead, framerate doesn't matter
		CBasePlayer *pPlayer = UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CCSPlayer* csPlayer = ToCSPlayer( pPlayer );

		if ( csPlayer && pPlayer == CBasePlayer::GetLocalPlayer() )
		{
			ConVarRef round_start_reset_duck( "round_start_reset_duck" );
			round_start_reset_duck.SetValue( true );
			ConVarRef round_start_reset_speed( "round_start_reset_speed" );
			round_start_reset_speed.SetValue( true );

			//reset target ID 
			m_iIDEntIndex = 0;
			m_delayTargetIDTimer.Reset();
			m_iOldIDEntIndex = 0;
			m_holdTargetIDTimer.Reset();
			m_iTargetedWeaponEntIndex = 0;

			////  data collection for ammo remaining at death. OGS
			RecordAmmoForRound();
		}
		if( CSGameRules()->IsPlayingAnyCompetitiveStrictRuleset() && !g_HltvReplaySystem.GetHltvReplayDelay() )
		{
			if (csPlayer && csPlayer->IsLocalPlayer())
			{
				CRecipientFilter filter;
				filter.AddRecipient( this );
				PlayMusicSelection( filter, CSMUSIC_DEATHCAM );
			}
		}	
		UpdateGlowsForAllPlayers();
	}

	else if ( V_strcmp( "player_spawn", name ) == 0 )
	{
		FirePerfStatsEvent( PERF_STATS_PLAYER, 16, 1 );// look ahead, but not back
		if ( PlayerUserID == EventUserID )
		{
			// we've just spawned, so reset our entity id stuff
			m_iIDEntIndex = 0;
			m_delayTargetIDTimer.Reset();
			m_iOldIDEntIndex = 0;
			m_holdTargetIDTimer.Reset();
			m_iTargetedWeaponEntIndex = 0;
			m_flLastFiredWeaponTime = 0;

			m_nLastKillerDamageTaken = 0;
			m_nLastKillerHitsTaken = 0;
			m_nLastKillerDamageGiven = 0;
			m_nLastKillerHitsGiven = 0;

			m_flHealthFadeValue = 100.0f;
			m_flHealthFadeAlpha = 0.0f;

			RemoveC4Effect( false );
			
			CancelFreezeCamFlashlightEffect();

			CreateClientEffectModels();

			if ( IsLocalPlayer() && CSGameRules() && CSGameRules()->IsPlayingGunGameDeathmatch() )
				m_bShouldAutobuyDMWeapons = true;
			
			// 
			//if ( IsLocalPlayer() && !IsBot() )
			//{
			//	UI_COMPONENT_BROADCAST_EVENT( GameState, PlayerSpawning )
			//}

			ClearAllBulletHitModels();

			// This code allowed us to measure discrepency between client and server bullet hits.
			// It became obsolete when we started using a separate seed for client and server
			// to eliminate 'rage' hacks.
			//
			m_vecBulletVerifyListClient.clear();
			m_vecBulletVerifyListServer.clear();
			m_ui8ClientServerHitDifference = 0;

			UpdateAddonModels( true );

			m_flLastSpawnTimeIndex = gpGlobals->curtime;

			m_pViewmodelArmConfig = nullptr;

			if ( m_bUseNewAnimstate && m_PlayerAnimStateCSGO )
			{
				m_PlayerAnimStateCSGO->Reset();
			}

		}

		if ( IsLocalPlayer() )
		{
			UpdateGlowsForAllPlayers();

			if ( CSGameRules() && CSGameRules()->IsPlayingGunGameProgressive() )
			{
				m_isCurrentGunGameTeamLeader = entindex() == GetGlobalTeam( GetTeamNumber() )->GetGGLeader( GetTeamNumber() );
			}
		}

	}
	else if ( V_strcmp( "weapon_fire", name ) == 0 )
	{
		if ( PlayerUserID == EventUserID )
		{
			// we just fired our weapon
			m_flLastFiredWeaponTime = gpGlobals->curtime;
		}
	}
	else if ( V_strcmp( "assassination_target_killed", name ) == 0 )
	{
	}
	else if ( V_strcmp( "add_bullet_hit_marker", name ) == 0 )
	{
		//FirePerfStatsEvent( PERF_STATS_BULLET );
		if ( PlayerUserID == EventUserID )
		{
			int nBoneIndex = event->GetInt( "bone", 0 );

			Vector hitPos = Vector( event->GetFloat("pos_x",0), event->GetFloat("pos_y",0), event->GetFloat("pos_z",0) );
			QAngle hitAng = QAngle( event->GetFloat("ang_x",0), event->GetFloat("ang_y",0), event->GetFloat("ang_z",0) );
			Vector vecStartPos = Vector( event->GetFloat("start_x",0), event->GetFloat("start_y",0), event->GetFloat("start_z",0) );

			if ( nBoneIndex >= 0 && hitPos.IsValid() && hitAng.IsValid() )
			{
				VMatrix matLocalOffset = SetupMatrixOrgAngles( hitPos, hitAng );
				CBulletHitModel *pBulletHitModel = NewEntity< CBulletHitModel >(  );
				pBulletHitModel->AttachToPlayer( this, nBoneIndex, matLocalOffset.As3x4(), event->GetBool( "hit", false ), vecStartPos );
				m_vecBulletHitModels.push_back( pBulletHitModel );
				if ( std::ssize( m_vecBulletHitModels ) > 25 )
				{
					m_vecBulletHitModels[0]->Release();
					m_vecBulletHitModels.erase( m_vecBulletHitModels.begin() + 0 );
				}
			}
		}
	}
}

// This code allowed us to measure discrepency between client and server bullet hits.
// It became obsolete when we started using a separate seed for client and server
// to eliminate 'rage' hacks.
//
bool __MsgFunc_ReportHit( const ks::net::CCSUsrMsg_ReportHit &msg )
{
	if ( msg.pos_x.has_value() && msg.pos_y.has_value() && msg.pos_z.has_value() && msg.timestamp.has_value() )
	{
		Vector vecServerHitPos = Vector( msg.pos_x, msg.pos_y, msg.pos_z );
		float flServerHitTime = msg.timestamp;

		CBasePlayer *pPlayer = CBasePlayer::GetLocalPlayer();
		if ( pPlayer )
		{
			CCSPlayer* pCSPlayer = ToCSPlayer( pPlayer );

			if ( pCSPlayer)
			{
				pCSPlayer->m_vecBulletVerifyListServer.push_back( clientHitVerify_t( vecServerHitPos, flServerHitTime, gpGlobals->curtime + 10 ) );
			}

		}
	}

	return true;
}
USER_MESSAGE_REGISTER( ReportHit );

void CCSPlayer::CompareClientServerBulletHits( void )
{
	// remove server hits that have matching hits on client
	for ( int s = (int)std::ssize( m_vecBulletVerifyListServer ) - 1; s >= 0; s-- )
	{
		for ( int c = (int)std::ssize( m_vecBulletVerifyListClient ) - 1; c >= 0; c-- )
		{
			if ( CloseEnough( m_vecBulletVerifyListServer[ s ].vecPosition, m_vecBulletVerifyListClient[ c ].vecPosition, 1.0f ) )
			{
				m_vecBulletVerifyListServer.erase( m_vecBulletVerifyListServer.begin() + s );
				break;
			}
		}
	}

	// record the unmatched server hits.
	m_ui8ClientServerHitDifference = std::min<std::common_type_t<int, std::common_type_t<long int, long int>>>( 255, std::ssize( m_vecBulletVerifyListServer ) );

	m_vecBulletVerifyListServer.clear();
	m_vecBulletVerifyListClient.clear();

}

//=============================================================================
// HPE_END
//=============================================================================

static void ClientBuyHelperForwardToServer( char const *szCommand, char const *szParam )
{
	CBasePlayer *pPlayer = CBasePlayer::GetLocalPlayer();
	if ( !pPlayer )
		return;

	if ( engine->IsHLTV() )
		return;

	if ( !szParam )
	{
		// just forward the command without parameters
		engine->ServerCmd( szCommand );
	}
	else
	{
		// forward the command with parameter
		char command[ 256 ] = {};
		V_snprintf( command, sizeof( command ), "%s \"%s\"", szCommand, szParam );
		engine->ServerCmd( command );
	}
}

static void autobuy( const CCommand &args );
static ConCommand autobuy_command( side_registry(), "autobuy", autobuy, "Attempt to purchase items with the order listed in cl_autobuy", FCVAR_CLIENTCMD_CAN_EXECUTE );
extern ConVar cl_autobuy;
static void autobuy( const CCommand &args )
{
	ClientBuyHelperForwardToServer( "autobuy", cl_autobuy.GetString() );
}
static void rebuy( const CCommand &args );
static ConCommand rebuy_command( side_registry(), "rebuy", rebuy, "Attempt to repurchase items with the order listed in cl_rebuy", FCVAR_CLIENTCMD_CAN_EXECUTE );
extern ConVar cl_rebuy;
static void rebuy( const CCommand &args )
{
	ClientBuyHelperForwardToServer( "rebuy", cl_rebuy.GetString() );
}

static void dm_togglerandomweapons( const CCommand &args );
static ConCommand dm_togglerandomweapons_command( side_registry(), "dm_togglerandomweapons", dm_togglerandomweapons, "Turns random weapons in deathmatch on/off", FCVAR_CLIENTCMD_CAN_EXECUTE | FCVAR_SERVER_CAN_EXECUTE );
static void dm_togglerandomweapons( const CCommand &args )
{
	CBasePlayer *pLocalPlayer = CBasePlayer::GetLocalPlayer();
	CCSPlayer* pPlayer = ToCSPlayer(pLocalPlayer);
	if ( pPlayer )
		pPlayer->ToggleRandomWeapons();
}

void CCSPlayer::ToggleRandomWeapons( void )
{
	ConVarRef cl_dm_buyrandomweapons( "cl_dm_buyrandomweapons" );
	float flTimeLeft = m_fImmuneToGunGameDamageTime - gpGlobals->curtime;
	if ( cl_dm_buyrandomweapons.GetBool() )
	{
		cl_dm_buyrandomweapons.SetValue(false);
		if ( flTimeLeft <= 0 )
		{
			GetCenterPrint()->Print( "#SFUI_Notice_DM_RandomOFF" );
		}
	}
	else
	{
		cl_dm_buyrandomweapons.SetValue(true);
		if ( flTimeLeft <= 0 )
		{
			GetCenterPrint()->Print( "#SFUI_Notice_DM_RandomON" );
		}
		engine->ClientCmd_Unrestricted( "buyrandom" );
	}

	CLocalPlayerFilter filter;
	EmitSound( filter, GetSoundSourceIndex(), "BuyPreset.Updated" );
}

bool CCSPlayer::ShouldShowTeamPlayerColors( int nOtherTeamNum )
{
	ConVarRef cl_teammate_colors_show( "cl_teammate_colors_show" );
	if ( cl_teammate_colors_show.GetBool( ) == false || engine->IsHLTV( ) )
		return false;

	if ( nOtherTeamNum != TEAM_CT && nOtherTeamNum != TEAM_TERRORIST )
		return false;

	int nMaxPlayers = CCSGameRules::GetMaxPlayers();
	
	bool bShowColor = (nMaxPlayers <= 10) && CSGameRules() && CSGameRules()->IsPlayingAnyCompetitiveStrictRuleset() && (nOtherTeamNum == GetTeamNumber());

	return bShowColor;
}

bool CCSPlayer::ShouldShowTeamPlayerColorLetters( void )
{
	ConVarRef cl_teammate_colors_show( "cl_teammate_colors_show" );
	if ( cl_teammate_colors_show.GetInt() == 2 && engine->IsHLTV() == false )
		return true;

	return false;
}

static void ForwardEndMatchVoteNextMapToServer( const CCommand &args )
{
	if ( engine->IsPlayingDemo() )
		return;

	if ( args.ArgC() == 1 )
	{
		// just forward the command without parameters
		engine->ServerCmd( args[ 0 ] );
	}
	else if ( args.ArgC() == 2 )
	{
		// forward the command with parameter
		char command[128];
		V_snprintf( command, sizeof(command), "%s \"%s\"", args[ 0 ], args[ 1 ] );
		engine->ServerCmd( command );
	}
}

static void endmatch_votenextmap( const CCommand &args );
static ConCommand endmatch_votenextmap_command( side_registry(), "endmatch_votenextmap", endmatch_votenextmap, "Votes for the next map at the end of the match", FCVAR_CLIENTCMD_CAN_EXECUTE );
static void endmatch_votenextmap( const CCommand &args )
{
	CBasePlayer *pPlayer = CBasePlayer::GetLocalPlayer();
	if ( !pPlayer || g_bEngineIsHLTV || pPlayer->GetTeamNumber() == TEAM_SPECTATOR )
		return;

	if ( args.ArgC() != 2 )
		return;

	ForwardEndMatchVoteNextMapToServer( args );
}

void CCSPlayer::UpdateGlowsForAllPlayers( void )
{
	for ( int i = 1; i <= MAX_PLAYERS; i++ )
	{
		CCSPlayer *pPlayer = ToCSPlayer( UTIL_PlayerByIndex( i ) );
		if ( pPlayer )
		{
			pPlayer->UpdateGlows();
		}
	}
}

static bool GlowEffectHLTVReplay( CCSPlayer* thisPlayer, CCSPlayer* pLocalPlayer, GlowRenderStyle_t& glowStyle, Vector& glowColor, float& alphaStart, float& alpha, float& timeStart, float& timeTarget, bool& animate )
{
	if ( g_HltvReplaySystem.GetHltvReplayDelay() && spec_replay_outline.GetInt() != 3 )
	{
		if ( spec_replay_outline.GetInt() && ( thisPlayer->entindex() == g_HltvReplaySystem.GetPrimaryVictimEntIndex() ) )
		{
			glowColor.Init( 1, 1, 1 );
			alpha = 0.6f;
			return true;
		}
	}
	else if ( g_HltvReplaySystem.IsDemoPlayback() && g_HltvReplaySystem.IsDemoPlaybackLowLights() && spec_replay_outline.GetInt() )
	{
		if ( g_HltvReplaySystem.GetDemoPlaybackPlayer() == thisPlayer )
		{
			glowColor.Init( 1, 1, 1 );
			alpha = 0.8f;
			return true;
		}
	}

	return false;
}

static bool GlowEffectSensorGrenade( CCSPlayer* thisPlayer, CCSPlayer* pLocalPlayer, GlowRenderStyle_t& glowStyle, Vector& glowColor, float& alphaStart, float& alpha, float& timeStart, float& timeTarget, bool& animate )
{
	float detectionTime = thisPlayer->m_flDetectedByEnemySensorTime;

	// If we weren't detected by a sensor grenade, no glow
	if ( detectionTime <= 0.0f )
		return false;

	// If we are on the same team as the detected player, don't show
	if ( !pLocalPlayer )
		return false;
	if( pLocalPlayer->GetTeamNumber() == thisPlayer->GetTeamNumber() )
		return false;

	// If the detection was too long ago, no glow
	static const float kSensorGlowTime = 5.0f;
	if ( gpGlobals->curtime > ( detectionTime + kSensorGlowTime ) )
		return false;

	// glow red
	glowColor.x = ( 255.0f / 255.0f );
	glowColor.y = ( 78.0f / 255.0f );
	glowColor.z = ( 78.0f / 255.0f );

	// Animate from max to 0 over the sensor duration
	alphaStart = 0.6f;
	timeStart = detectionTime;
	alpha = 0.0f;
	timeTarget = detectionTime + kSensorGlowTime;
	animate = true;

	return true;
}

static bool GlowEffectGunGameLeader( CCSPlayer* thisPlayer, CCSPlayer* pLocalPlayer, GlowRenderStyle_t& glowStyle, Vector& glowColor, float& alphaStart, float& alpha, float& timeStart, float& timeTarget, bool& animate )
{
	if ( !pLocalPlayer )
		return false;

	if ( !CSGameRules()->IsPlayingGunGameProgressive() )
		return false;

	// Get current player's team
	int nTeam = -1;
	if ( thisPlayer->GetTeamNumber() == TEAM_CT )
		nTeam = TEAM_CT;
	else if ( thisPlayer->GetTeamNumber() == TEAM_TERRORIST )
		nTeam = TEAM_TERRORIST;

	// If current player isn't on a team, they won't glow
	if ( nTeam == -1 )
		return false;

	// if this player isn't winning on their team, they don't glow
	CTeam *team = GetGlobalTeam( nTeam );
	if ( !team )
		return false;
	if ( team->GetGGLeader( nTeam ) != thisPlayer->entindex() )
		return false;

	// if the player is at gold knife level, they don't glow
	int nMaxIndex = CSGameRules()->GetNumProgressiveGunGameWeapons( nTeam ) - 1;
	if ( thisPlayer->m_iGunGameProgressiveWeaponIndex >= nMaxIndex )
		return false;

	// If the local player is leading their team, they don't get to see the glow
	if ( pLocalPlayer->m_isCurrentGunGameTeamLeader
		|| pLocalPlayer->entindex() == GetGlobalTeam( pLocalPlayer->GetTeamNumber() )->GetGGLeader( pLocalPlayer->GetTeamNumber() ) )
		return false;

	// Otherwise they glow.  Pick a color based on the team.  Spectators always see team color glow, but players in-game just see red for the opposing leader.
	if ( pLocalPlayer->GetTeamNumber() != nTeam && ( pLocalPlayer->GetTeamNumber() == TEAM_CT || pLocalPlayer->GetTeamNumber() == TEAM_TERRORIST ) )
	{
		// "enemy", red
		glowColor.x = ( 255.0f / 255.0f );
		glowColor.y = ( 78.0f / 255.0f );
		glowColor.z = ( 78.0f / 255.0f );
	}
	else if ( nTeam == TEAM_CT )
	{
		// CT teammate blue
		glowColor.x = ( 114.0f / 255.0f );
		glowColor.y = ( 155.0f / 255.0f );
		glowColor.z = ( 221.0f / 255.0f );
	}
	else if ( nTeam == TEAM_TERRORIST )
	{
		// T teammate yellow
		glowColor.x = ( 224.0f / 255.0f );
		glowColor.y = ( 175.0f / 255.0f );
		glowColor.z = ( 86.0f / 255.0f );
	}

	// this is arms race glow, so use the edge highlight pulse effect style (doesn't show through walls)
	glowStyle = GLOWRENDERSTYLE_EDGE_HIGHLIGHT;

	// gun game alpha is the default 0.6f
	alpha = 0.6f;

	return true;
}

static bool GlowEffectSpectator( CCSPlayer* thisPlayer, CCSPlayer* pLocalPlayer, GlowRenderStyle_t& glowStyle, Vector& glowColor, float& alphaStart, float& alpha, float& timeStart, float& timeTarget, bool& animate )
{
	// Spectator rendering
	if ( !pLocalPlayer )
		return false;

	CCS_PlayerResource *cs_PR = entity_cast<CCS_PlayerResource>( g_PR );
	if ( cs_PR )
	{
		if ( cs_PR->GetTeam( thisPlayer->entindex() ) != thisPlayer->GetTeamNumber() )
		{
			//Msg( "Player resource disagrees on player team: %s\n", GetPlayerName() );
			return false;
		}
	}

	bool bRenderForSpectator = ( CanSeeSpectatorOnlyTools() && spec_show_xray.GetInt() );

	if ( !bRenderForSpectator && ( pLocalPlayer->IsAlive() || ( pLocalPlayer->GetObserverMode() <= OBS_MODE_FREEZECAM ) ) )
		return false;

	bool bRender = false;
	if ( mp_teammates_are_enemies.GetBool() && thisPlayer->IsOtherEnemy( pLocalPlayer->entindex() ) )  // if everyone is an enemy
	{
		// red
		glowColor.x = ( 242.0f / 255.0f );
		glowColor.y = ( 117.0f / 255.0f );
		glowColor.z = ( 117.0f / 255.0f );
		bRender = true;
	}
	else if ( ( thisPlayer->GetTeamNumber() == TEAM_CT ) && ( bRenderForSpectator || ( pLocalPlayer->GetAssociatedTeamNumber() == TEAM_CT ) ) )
	{
		// blue
		glowColor.x = ( 114.0f / 255.0f );
		glowColor.y = ( 155.0f / 255.0f );
		glowColor.z = ( 221.0f / 255.0f );
		bRender = true;
	}
	else if ( ( thisPlayer->GetTeamNumber() == TEAM_TERRORIST ) && ( bRenderForSpectator || ( pLocalPlayer->GetAssociatedTeamNumber() == TEAM_TERRORIST ) ) )
	{
		// yellow
		glowColor.x = ( 224.0f / 255.0f );
		glowColor.y = ( 175.0f / 255.0f );
		glowColor.z = ( 86.0f / 255.0f );
		bRender = true;
	}

	// Check for xray highlight of currently selected player
	int nTargetSpec = g_bEngineIsHLTV ? HLTVCamera()->GetCurrentOrLastTarget() : ( pLocalPlayer->GetObserverTarget() ? pLocalPlayer->GetObserverTarget()->entindex() : -1 );
	if ( nTargetSpec == thisPlayer->entindex() )
	{
		bool bShowSelected =
			// we must alraedy be eligible to xray this player to highlight them as selected
			bRender &&
			// $$$REI I think this is a proxy for "is this a competitive mode game"
			( CCSGameRules::GetMaxPlayers() <= 10 ) &&
			// no selection highlight in dm/armsrace ($$$REI Why?)
			!( CSGameRules()->IsPlayingGunGameDeathmatch() || CSGameRules()->IsPlayingGunGameProgressive() ) &&
			// must be in 'free' observer mode otherwise we are already tethered to the selected player
			( pLocalPlayer->GetObserverMode() == OBS_MODE_FIXED || pLocalPlayer->GetObserverMode() == OBS_MODE_ROAMING );

		// always highlight the selected player when we are interpolating to them
		if ( pLocalPlayer->IsInObserverInterpolation() )
			bShowSelected = true;

		if ( bShowSelected )
		{
			glowColor.x = ( 255.0f / 255.0f );
			glowColor.y = ( 255.0f / 255.0f );
			glowColor.z = ( 255.0f / 255.0f );
			bRender = true;
		}
	}

	if ( !bRender )
		return false;

	// turn down spectator xray if player is quiet
	float fSpecGlowSilentFactor = spec_glow_silent_factor.GetFloat();
	float fSpecGlowSpikeFactor = spec_glow_spike_factor.GetFloat();
	float fSpecGlowFullTime = spec_glow_full_time.GetFloat();
	float fSpecGlowDecayTime = spec_glow_decay_time.GetFloat();
	float fSpecGlowSpikeTime = spec_glow_spike_time.GetFloat();

	float lastNoiseTime = thisPlayer->m_flLastMadeNoiseTime;

	if ( gpGlobals->curtime >= ( lastNoiseTime + fSpecGlowFullTime + fSpecGlowDecayTime ) )
	{
		// quiet
		alpha = fSpecGlowSilentFactor;
	}
	else if( gpGlobals->curtime >= ( lastNoiseTime + fSpecGlowFullTime ) )
	{
		// animate to 'quiet' alpha over the decay time
		timeStart = lastNoiseTime + fSpecGlowFullTime;
		alphaStart = 1.0f;

		timeTarget = lastNoiseTime + fSpecGlowFullTime + fSpecGlowDecayTime;
		alpha = fSpecGlowSilentFactor;

		animate = true;
	}
	else if( gpGlobals->curtime >= ( lastNoiseTime + fSpecGlowSpikeTime * 2.0f ) )
	{
		// regular "recently noisy" level.  still use 'animation' code here so we get a notification when full time expires
		timeStart = lastNoiseTime + fSpecGlowSpikeTime * 2.0f;
		alphaStart = 1.0f;

		timeTarget = lastNoiseTime + fSpecGlowFullTime;
		alpha = 1.0f;

		animate = true;
	}
	else if( gpGlobals->curtime >= ( lastNoiseTime + fSpecGlowSpikeTime ) )
	{
		// animate from spiked value to 1.0f
		timeStart = lastNoiseTime + fSpecGlowSpikeTime;
		alphaStart = fSpecGlowSpikeFactor;

		timeTarget = lastNoiseTime + fSpecGlowSpikeTime * 2.0f;
		alpha = 1.0f;

		animate = true;
	}
	else if ( gpGlobals->curtime >= lastNoiseTime )
	{
		// animate from current alpha to spike
		// note that we use current time here, instead of lastnoisetime.  this is because we might not update right away when the noise happens
		// if we are off by too much, we might lose the spike-drop animation, but that's better than losing the spike start animation.
		// if we really care, we could store an extra variable saying we are in the spike animation, but i might cut this feature anyways. 
		timeStart = gpGlobals->curtime;
		alphaStart = alphaStart * (1.0f / 0.6f); // we are going to multiply by 0.6f below; we really want to leave it untouched

		timeTarget = gpGlobals->curtime + fSpecGlowSpikeTime;
		alpha = fSpecGlowSpikeFactor;

		animate = true;
	}
	else
	{
		// somehow we made noise in the future?  just treat it as normal
		alpha = 1.0f;
	}

	// drop values (remnant of legacy glow code that 1.0 really means 0.6)
	alpha *= 0.6f;
	alphaStart *= 0.6f;

	return true;
}

typedef bool( *tGetGlowFunc )( CCSPlayer* thisPlayer, CCSPlayer* localPlayer, GlowRenderStyle_t& glowStyle, Vector& glowColor, float& alphaStart, float& alpha, float& timeStart, float& timeTarget, bool& animate );

void CCSPlayer::UpdateGlows( void )
{
	CCSPlayer *pLocalPlayer = CCSPlayer::GetLocalCSPlayer();

	//////////////////////////////////////////////////////////////////////////
	// First handle screen effects
	// TODO: Doesn't really belong in UpdateGlow(), but right now they update
	//       at the same time as glow effects

	// If we are winning arms race so that we glow to other players, put a glow effect on our screen to warn us
	if ( CSGameRules()->IsPlayingGunGameProgressive()
		&& pLocalPlayer == this
		&& IsAlive()
		&& ( m_isCurrentGunGameTeamLeader || entindex() == GetGlobalTeam( GetTeamNumber() )->GetGGLeader( GetTeamNumber() ) )
		&& ( m_iGunGameProgressiveWeaponIndex < ( CSGameRules()->GetNumProgressiveGunGameWeapons( GetTeamNumber() ) - 1 ) )
		)
	{
		float flAlphaScaler = 1.0f; // was some commented out code here to fade it based on time since firing

		if ( !m_ARScreenGlowEffect.IsValid() )
		{
			Vector vecOffset = Vector( 0, 0, 64 );//GetEyeOffset();

			m_ARScreenGlowEffect = ParticleProp()->Create( "ar_screenglow_leader_red", PATTACH_CUSTOMORIGIN );

			if ( m_ARScreenGlowEffect.IsValid() )
			{
				//m_ARScreenGlowEffect->m_pDef->SetDrawThroughLeafSystem( false );

				ParticleProp()->AddControlPoint( m_ARScreenGlowEffect, 1, this, PATTACH_CUSTOMORIGIN );
				m_ARScreenGlowEffect->SetControlPointEntity( 0, this );
				m_ARScreenGlowEffect->SetControlPointEntity( 1, this );
				m_ARScreenGlowEffect->SetControlPoint( 0, GetAbsOrigin() );
				m_ARScreenGlowEffect->SetControlPoint( 1, Vector( flAlphaScaler*0.65, 0, 0 ) );
				m_ARScreenGlowEffect->StartEmission();
				m_ARScreenGlowEffect->SetDrawn( true );
			}
		}
		else // m_ARScreenGlowEffect.IsValid()
		{
			m_ARScreenGlowEffect->SetControlPoint( 1, Vector( flAlphaScaler*0.65, 0, 0 ) );
			if ( flAlphaScaler > 0 )
				m_fNextGlowCheckInterval = 0.05f;
		}
	}
	else if ( m_ARScreenGlowEffect.IsValid() )
	{
		m_ARScreenGlowEffect->StopEmission();
		m_ARScreenGlowEffect->SetRemoveFlag();
		m_ARScreenGlowEffect = nullptr;
	}

	// in order of priority
	static const tGetGlowFunc kGlowFuncs[] =
	{
		GlowEffectHLTVReplay,
		GlowEffectSensorGrenade,
		GlowEffectGunGameLeader,
		GlowEffectSpectator,
		nullptr
	};

	m_fNextGlowCheckInterval = GLOWUPDATE_DEFAULT_THINK_INTERVAL;

	bool bRender = false;
	Vector glowColor = vec3_origin;
	GlowRenderStyle_t glowStyle = GLOWRENDERSTYLE_DEFAULT;
	//	bool bRenderInside = false;
	float flAlphaStart = m_fGlowAlpha;
	float flAlpha = 1.0f;
	float flAlphaStartTime = gpGlobals->curtime;
	float flAlphaTargetTime = gpGlobals->curtime;
	bool animate = false;

	for ( const tGetGlowFunc* pGlowFunc = kGlowFuncs; *pGlowFunc != nullptr; ++pGlowFunc )
	{
		if ( ( *pGlowFunc )( this, pLocalPlayer, glowStyle, glowColor, flAlphaStart, flAlpha, flAlphaStartTime, flAlphaTargetTime, animate ) )
		{
			bRender = true;
			break;
		}
	}

	m_GlowObject.SetRenderFlags( bRender, false );
	//m_GlowObject.SetRenderFlags( !bRenderInside, bRender, bRenderInside );
	m_GlowObject.SetRenderStyle( glowStyle );
	m_GlowObject.SetColor( glowColor );

	if( bRender && animate )
	{
		// set up animation
		if(flAlphaTargetTime > flAlphaStartTime && flAlphaTargetTime > gpGlobals->curtime )
		{
			m_fGlowAlpha = Lerp( ( gpGlobals->curtime - flAlphaStartTime ) / ( flAlphaTargetTime - flAlphaStartTime ), flAlphaStart, flAlpha );
			m_fGlowAlphaTarget = flAlpha;
			m_fGlowAlphaTargetTime = flAlphaTargetTime;
		}
		else
		{
			m_fGlowAlphaTargetTime = -1.0f;
			m_fGlowAlpha = m_fGlowAlphaTarget = flAlpha;
		}
	}
	else
	{
		m_fGlowAlphaTargetTime = -1.0f;
		m_fGlowAlpha = m_fGlowAlphaTarget = flAlpha;
	}
	m_fGlowAlphaUpdateTime = gpGlobals->curtime;

	m_GlowObject.SetAlpha( bRender ? m_fGlowAlpha : 0.0f );
}

void CCSPlayer::AnimateGlows( void )
{
	// Lerp towards the target
	float totalTimeRemaining = m_fGlowAlphaTargetTime - m_fGlowAlphaUpdateTime;
	float timeUsed = gpGlobals->curtime - m_fGlowAlphaUpdateTime;
	float percent;
	
	if ( timeUsed < totalTimeRemaining && totalTimeRemaining > 0 )
	{
		percent = timeUsed / totalTimeRemaining;
	}
	else
	{
		percent = 1.0f;
	}

	if ( percent < 1.0f )
	{
		// animate
		float newAlpha = Lerp( percent, m_fGlowAlpha, m_fGlowAlphaTarget );
		m_fGlowAlpha = newAlpha;
		m_fGlowAlphaUpdateTime = gpGlobals->curtime;
		m_GlowObject.SetAlpha( newAlpha );
	}
	else
	{
		// otherwise we are done with the animation, finish it and check if there is a new state
		m_fGlowAlpha = m_fGlowAlphaTarget;
		m_fGlowAlphaUpdateTime = m_fGlowAlphaTargetTime;
		m_fGlowAlphaTargetTime = -1.0f;
		m_GlowObject.SetAlpha( m_fGlowAlphaTarget );
		UpdateGlows();
	}
}

void CCSPlayer::Spawn_Impl( void )
{
	m_flLastSpawnTimeIndex = gpGlobals->curtime;

	BaseClass::Spawn_Impl();

	if ( m_bUseNewAnimstate && m_PlayerAnimStateCSGO )
	{
		m_PlayerAnimStateCSGO->Reset();
		m_PlayerAnimStateCSGO->Update( EyeAngles()[YAW], EyeAngles()[PITCH] );
	}

	m_roundEndAmmoCount = roundEndAmmoCount_t();	// clear data
}

////  data collection for ammo remaining at death. OGS
void CCSPlayer::RecordAmmoForRound( void )
{
	CBaseCombatWeapon *pWeapon;

	if ( !IsControllingBot() && !IsHLTV() && !g_HltvReplaySystem.GetHltvReplayDelay() )
	{
		// PRIMARY WEAPON
		pWeapon = Weapon_GetSlot( WEAPON_SLOT_RIFLE );

		if ( pWeapon )
		{
			m_roundEndAmmoCount.nPrimaryWeaponDefIndex = pWeapon->GetEconItemView()->GetItemDefinition()->GetDefinitionIndex();
			m_roundEndAmmoCount.nPrimaryWeaponAmmoCount = pWeapon->Clip1() + pWeapon->GetReserveAmmoCount( AMMO_POSITION_PRIMARY );
		}

		// SECONDARY WEAPON
		pWeapon = Weapon_GetSlot( WEAPON_SLOT_PISTOL );
		if ( pWeapon )
		{
			m_roundEndAmmoCount.nSecondaryWeaponDefIndex = pWeapon->GetEconItemView()->GetItemDefinition()->GetDefinitionIndex();
			m_roundEndAmmoCount.nSecondaryWeaponAmmoCount = pWeapon->Clip1() + pWeapon->GetReserveAmmoCount( AMMO_POSITION_PRIMARY );
		}
	}
}

void CCSPlayer::UpdateOnRemove_Impl( void )
{
	if ( m_ARScreenGlowEffect.IsValid() && m_ARScreenGlowEffect->IsValid() )
	{
		m_ARScreenGlowEffect->StopEmission();
		m_ARScreenGlowEffect->SetRemoveFlag();
		m_ARScreenGlowEffect = nullptr;
	}

	CancelFreezeCamFlashlightEffect();

	BaseClass::UpdateOnRemove_Impl();
}

//--------------------------------------------------------------------------------------------------------
void CCSPlayer::OnSetDormant_Impl( bool bDormant )
{

	if ( bDormant )
	{
		// Turn off effects if we're going dormant
		if ( m_ARScreenGlowEffect.IsValid() )
		{
			m_ARScreenGlowEffect->StopEmission();
			m_ARScreenGlowEffect->SetRemoveFlag();
			m_ARScreenGlowEffect = nullptr;
		}

		//if ( m_AdrenalineScreenEffect.IsValid() )
		//{
		//	m_AdrenalineScreenEffect->StopEmission();
		//	m_AdrenalineScreenEffect->SetRemoveFlag();
		//	m_AdrenalineScreenEffect = NULL;
		//}

		if ( !IsAnimLODflagSet( ANIMLODFLAG_DORMANT ) )
		{
			m_nAnimLODflagsOld &= ~ANIMLODFLAG_DORMANT;
		}
		SetAnimLODflag( ANIMLODFLAG_DORMANT );
	}
	else
	{
		if ( IsAnimLODflagSet( ANIMLODFLAG_DORMANT ) )
		{
			m_nAnimLODflagsOld |= ANIMLODFLAG_DORMANT;
		}
		UnSetAnimLODflag( ANIMLODFLAG_DORMANT );
	}

	BaseClass::OnSetDormant_Impl( bDormant );
}

bool CCSPlayer::HasDefuser() const
{
	return m_bHasDefuser;
}

void CCSPlayer::GiveDefuser()
{
	m_bHasDefuser = true;
}

void CCSPlayer::RemoveDefuser()
{
	m_bHasDefuser = false;
}

bool CCSPlayer::HasNightVision() const
{
	return m_bHasNightVision;
}

bool CCSPlayer::IsVIP() const
{
	CCS_PlayerResource *pCSPR = (CCS_PlayerResource* )GameResources();

	if ( !pCSPR )
		return false;

	return pCSPR->IsVIP( entindex() );
}

CCSPlayer* CCSPlayer::GetLocalCSPlayer()
{
	return (CCSPlayer* )CBasePlayer::GetLocalPlayer();
}

CSPlayerState CCSPlayer::State_Get() const
{
	return m_iPlayerState;
}

float CCSPlayer::GetMinFOV_Impl() const
{
	// Min FOV for AWP.
	return 10;
}

int CCSPlayer::GetAccount() const
{
	return m_iAccount;
}

int CCSPlayer::PlayerClass() const
{
	return m_iClass;
}

bool CCSPlayer::CanShowTeamMenu() const
{
	return ( CSGameRules() && !CSGameRules()->IsQueuedMatchmaking() && !CSGameRules()->IsPlayingCooperativeGametype() && !IsHLTV() );
}

int CCSPlayer::ArmorValue() const
{
	return m_ArmorValue;
}

bool CCSPlayer::HasHelmet() const
{
	return m_bHasHelmet;
}

bool CCSPlayer::HasHeavyArmor() const
{
	return m_bHasHeavyArmor;
}

bool CCSPlayer::RenderLocalScreenSpaceEffect( CStrikeScreenSpaceEffect effect, IMatRenderContext *pRenderContext, int x, int y, int w, int h )
{
	CCSPlayer *pLocalPlayer = CCSPlayer::GetLocalCSPlayer();
	if ( pLocalPlayer )
	{
		return pLocalPlayer->DrawScreenSpaceVomitParticles( pRenderContext );
	}

	return false;
}

int CCSPlayer::DrawModel_Impl( int flags, const RenderableInstance_t &instance )
{
	if ( IsAnimLODflagSet(ANIMLODFLAG_OUTSIDEVIEWFRUSTUM) || IsDormant() || !IsVisible() )
	{

		if ( !IsVisible() )
		{
			// fixme: players spectators fly towards return false to IsVisible? Special case for now:
			CBasePlayer *pLocalPlayer = CBasePlayer::GetLocalPlayer();

			if ( pLocalPlayer && 
				 pLocalPlayer->GetObserverInterpState() == OBSERVER_INTERP_TRAVELING && 
				 pLocalPlayer->GetObserverTarget() == ToBasePlayer(this) )
			{
				return BaseClass::DrawModel_Impl( flags, instance );
			}
		}

		return 0;
	}

	return BaseClass::DrawModel_Impl( flags, instance );
}

// bool CCSPlayer::RenderScreenSpaceEffect( PortalScreenSpaceEffect effect, IMatRenderContext *pRenderContext, int x, int y, int w, int h )
// {
// 	bool result = false;
// 	switch ( effect )
// 	{
// 		case PAINT_SCREEN_SPACE_EFFECT:
// 			result = RenderScreenSpacePaintEffect( pRenderContext );
// 			break;
// 	}
// 
// 	return result;
// }

static void SetRenderTargetAndViewPort( ITexture *rt )
{
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->SetRenderTarget( rt );
	if ( rt )
	{
		pRenderContext->Viewport( 0, 0, rt->GetActualWidth(), rt->GetActualHeight() );
	}
}

//--------------------------------------------------------------------------------------------------------
bool CCSPlayer::AreScreenSpaceVomitParticlesActive( void ) const
{
	if ( !m_ARScreenGlowEffect.IsValid() )
	{
		return false;
	}
	if ( !m_ARScreenGlowEffect->IsValid() )
	{
		return false;
	}

	return true;
}

bool CCSPlayer::DrawScreenSpaceVomitParticles( IMatRenderContext *pRenderContext )
{
	if ( AreScreenSpaceVomitParticlesActive() )
	{
//  		pRenderContext->PushRenderTargetAndViewport();
//  		ITexture* pDestRenderTarget = materials->FindTexture( "_rt_SmallFB1", TEXTURE_GROUP_RENDER_TARGET );
//  		SetRenderTargetAndViewPort( pDestRenderTarget );
//  		pRenderContext->ClearColor4ub( 128, 128, 0, 0 );
//  		pRenderContext->ClearBuffers( true, false, false );

 		RenderableInstance_t instance;
 		instance.m_nAlpha = 255;
 		m_ARScreenGlowEffect->DrawModel( 1, instance );

// 		if ( IsGameConsole() )
// 		{
// 			pRenderContext->CopyRenderTargetToTextureEx( pDestRenderTarget, 0, NULL, NULL );
// 		}
// 
 		//pRenderContext->PopRenderTargetAndViewport();

		return true;
	}

	return false;
}

// --------------------------------------------------------------------------------------------------------
// void CCSPlayer::DrawScreenSpaceVomitParticles( void )
// {
// 	if ( !m_ARScreenGlowEffect.IsValid() )
// 	{
// 		return;
// 	}
// 	if ( !m_ARScreenGlowEffect->IsValid() )
// 	{
// 		return;
// 	}
// 
// 	RenderableInstance_t instance;
// 	instance.m_nAlpha = 255;
// 	m_ARScreenGlowEffect->DrawModel( 1, instance );
// }

float g_flFattenAmt = 4;
void CCSPlayer::GetShadowRenderBounds_Impl( Vector &mins, Vector &maxs, ShadowType_t shadowType )
{

	if ( shadowType == SHADOWS_SIMPLE )
	{
		// Don't let the render bounds change when we're using blobby shadows, or else the shadow
		// will pop and stretch.
		mins = CollisionProp()->OBBMins();
		maxs = CollisionProp()->OBBMaxs();
	}
	else
	{
		GetRenderBounds( mins, maxs );

		// We do this because the normal bbox calculations don't take pose params into account, and 
		// the rotation of the guy's upper torso can place his gun a ways out of his bbox, and 
		// the shadow will get cut off as he rotates.
		//
		// Thus, we give it some padding here.
		mins -= Vector( g_flFattenAmt, g_flFattenAmt, 0 );
		maxs += Vector( g_flFattenAmt, g_flFattenAmt, 0 );
	}

}

void CCSPlayer::GetRenderBounds_Impl( Vector& theMins, Vector& theMaxs )
{
	// TODO POSTSHIP - this hack/fix goes hand-in-hand with a fix in CalcSequenceBoundingBoxes in utils/studiomdl/simplify.cpp.
	// When we enable the fix in CalcSequenceBoundingBoxes, we can get rid of this.
	//
	// What we're doing right here is making sure it only uses the bbox for our lower-body sequences since,
	// with the current animations and the bug in CalcSequenceBoundingBoxes, are WAY bigger than they need to be.
	CBaseAnimating::GetRenderBounds_Impl( theMins, theMaxs );

	// If we're ducking, we should reduce the render height by the difference in standing and ducking heights.
	// This prevents shadows from drawing above ducking players etc.
	if ( GetFlags() & FL_DUCKING )
	{
		theMaxs.z -= 18.5f;
	}
}

bool CCSPlayer::GetShadowCastDirection_Impl( Vector *pDirection, ShadowType_t shadowType ) const
{ 
	if ( shadowType == SHADOWS_SIMPLE )
	{
		// Blobby shadows should sit directly underneath us.
		pDirection->Init( 0, 0, -1 );
		return true;
	}
	else
	{
		return BaseClass::GetShadowCastDirection_Impl( pDirection, shadowType );
	}
}

void CCSPlayer::VPhysicsUpdate_Impl( IPhysicsObject *pPhysics )
{
	BaseClass::VPhysicsUpdate_Impl( pPhysics );
}

int CCSPlayer::GetIDTarget() const
{
	if ( !m_delayTargetIDTimer.IsElapsed() )
		return 0;

	if ( m_iIDEntIndex )
	{
		return m_iIDEntIndex;
	}

	if ( m_iOldIDEntIndex && !m_holdTargetIDTimer.IsElapsed() )
	{
		return m_iOldIDEntIndex;
	}

	return 0;
}

int CCSPlayer::GetTargetedWeapon( void ) const
{
	return m_iTargetedWeaponEntIndex;
}

void CCSPlayer::UpdateRadioHeadIcon( bool bRadio )
{
	bRadio = ( bRadio && ShouldShowRadioHeadIcon() );

	CCSPlayer *pPlayer = CCSPlayer::GetLocalCSPlayer();

	if ( bRadio )
	{
		if ( !m_radioHeadIconParticleEffect.IsValid() && (pPlayer && pPlayer != this) )
		{
			MDLCACHE_CRITICAL_SECTION();
			m_radioHeadIconParticleEffect = GetRadioHeadParticleEffect();
		}
	}
	else
	{
		if ( m_radioHeadIconParticleEffect.IsValid() )
		{
			m_radioHeadIconParticleEffect->StopEmission();
			m_radioHeadIconParticleEffect->SetRemoveFlag();
			m_radioHeadIconParticleEffect = nullptr;
		}
	}
}

bool CCSPlayer::ShouldShowRadioHeadIcon() const
{
	return GameRules() && GameRules()->IsMultiplayer();
}

Vector CCSPlayer::GetParticleHeadLabelOffset( void )
{
	Vector vecVoice;
	int iBIndex = LookupBone( "ValveBiped.Bip01_Head" );
	if ( iBIndex >= 0 )
	{
		Vector vecBone;
		QAngle angBone;
		GetBonePosition( iBIndex, vecBone, angBone );

		vecVoice = (vecBone - GetAbsOrigin()) + Vector( 0, 0, 12 );
	}
	else
	{
		vecVoice = (EyePosition() - GetAbsOrigin()) + Vector( 0.0f, 0.0f, GetClientVoiceMgr()->GetHeadLabelOffset() );
	}

	return vecVoice;
}

CNewParticleEffect *CCSPlayer::GetRadioHeadParticleEffect( void )
{
	Vector vecVoice = GetParticleHeadLabelOffset();
	if ( cl_teamid_overhead.GetInt() > 0 )
	{
		vecVoice += Vector( 0, 0, 18 );
	}

	return ParticleProp()->Create( GetRadioHeadParticleEffectName(), PATTACH_ABSORIGIN_FOLLOW, -1, vecVoice );
}

CNewParticleEffect *CCSPlayer::GetVOIPParticleEffect_Impl( void )
{
	return ParticleProp()->Create( GetVOIPParticleEffectName(), PATTACH_ABSORIGIN_FOLLOW, -1, GetParticleHeadLabelOffset() );
}

const char *CCSPlayer::GetHalloweenMaskModelAddon( CCSPlayer *pPlayer )
{ 
	int nMaskIndex = 0;

	bool bShowColor = ( CCSGameRules::GetMaxPlayers() <= 10 ) && CSGameRules() && CSGameRules()->IsPlayingAnyCompetitiveStrictRuleset();
	CCS_PlayerResource* pCSPR = ( CCS_PlayerResource* )g_PR;
	int nMainArraySize = std::size( s_HalloweenMaskModels );
	if ( bShowColor && pCSPR )
	{
		int playerIndex = 0;
		for ( int i = 0; i <= MAX_PLAYERS; i++ )
		{
			CBasePlayer* pCheckPlayer = UTIL_PlayerByIndex( i );
			if ( pCheckPlayer && pCheckPlayer == pPlayer )
			{
				playerIndex = i;
				break;
			}
		}
		int nColor = pCSPR->GetCompTeammateColor( playerIndex );
		if ( pPlayer->GetTeamNumber() == TEAM_TERRORIST )
			nColor += 5;

		if ( nColor < 0 )
			nMaskIndex = (pPlayer->entindex() + (CCSGameRules::GetMaxPlayers()-1));
		else
			nMaskIndex = nColor;

		return s_HalloweenMaskModelsCompetitive[nMaskIndex % std::size( s_HalloweenMaskModelsCompetitive )].model;
	}
	else
	{
		int nSeed = CSGameRules()->m_nHalloweenMaskListSeed;
		nMaskIndex = (pPlayer->entindex()+nSeed) % nMainArraySize;
	}

	if ( V_strcmp( s_HalloweenMaskModels[nMaskIndex].model, "tf2" ) == 0 )
	{
		nMaskIndex += RandomInt( 0, 6 );
		nMaskIndex = nMaskIndex % std::size( s_HalloweenMaskModelsTF2 );
		return s_HalloweenMaskModelsTF2[nMaskIndex].model;
	}

	return s_HalloweenMaskModels[nMaskIndex].model;
}


void CCSPlayer::CreateAddonModel( int i )
{
	/* Removed for partner depot */
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : bThirdperson - 
//-----------------------------------------------------------------------------
void CCSPlayer::ThirdPersonSwitch_Impl( bool bThirdperson )
{
	BaseClass::ThirdPersonSwitch_Impl( bThirdperson );

	if ( m_hCarriedHostageProp != nullptr )
	{
		CHostageCarriableProp *pHostageProp = static_cast< CHostageCarriableProp* >( m_hCarriedHostageProp.Get() );
		if ( pHostageProp )
		{
			UpdateHostageCarryModels();
		}
	}
}

void CCSPlayer::CalcView_Impl( Vector &eyeOrigin, QAngle &eyeAngles, float &zNear, float &zFar, float &fov )
{
	BaseClass::CalcView_Impl( eyeOrigin, eyeAngles, zNear, zFar, fov );

	//only modify the eye position for first-person players or observers
	if ( m_bUseNewAnimstate && m_PlayerAnimStateCSGO )
	{
		if ( IsLocalPlayer() && IsAlive() && ( !::input->CAM_IsThirdPerson() || cl_camera_height_restriction_debug.GetBool() ) )
		{
			m_PlayerAnimStateCSGO->ModifyEyePosition( eyeOrigin );
		}
		else if ( GetObserverMode() == OBS_MODE_IN_EYE )
		{
			CCSPlayer *pTargetPlayer = ToCSPlayer( GetLocalCSPlayer()->GetObserverTarget() );
			if ( pTargetPlayer )
			{
				pTargetPlayer->m_PlayerAnimStateCSGO->ModifyEyePosition( eyeOrigin );
			}
		}
	}

	CWeaponCSBase *pWeapon = GetActiveCSWeapon();
	if (pWeapon)
	{
		CIronSightController* pIronSightController = pWeapon->GetIronSightController();
		if (pIronSightController)
		{
			//bias the local client FOV change so ironsight transitions are nicer
			fov = pIronSightController->GetIronSightFOV(GetDefaultFOV(), true);
		}
	}

	contract_assert( eyeAngles.IsValid() && eyeOrigin.IsValid() );
}

inline constexpr int MP_TAUNT_PITCH = 0;
inline constexpr int MP_TAUNT_YAW = 1;
inline constexpr int MP_TAUNT_DIST = 2;

inline constexpr int MP_TAUNT_MAXYAW = 135;
inline constexpr int MP_TAUNT_MINYAW = -135;
inline constexpr int MP_TAUNT_MAXPITCH = 90;
inline constexpr int MP_TAUNT_MINPITCH = 0;
static constexpr auto MP_TAUNT_IDEALLAG = 4.0f;

static Vector MP_TAUNTCAM_HULL_MIN( -9.0f, -9.0f, -9.0f );
static Vector MP_TAUNTCAM_HULL_MAX( 9.0f, 9.0f, 9.0f );

//ConVar sv_slomo_death_cam_speed( "sv_slomo_death_cam_speed", "0.3", FCVAR_CHEAT | FCVAR_REPLICATED );
//ConVar sv_slomo_death_cam_dist( "sv_slomo_death_cam_dist", "180", FCVAR_CHEAT | FCVAR_REPLICATED );

void CCSPlayer::UpdateHostageCarryModels()
{
	if ( m_hCarriedHostage )
	{
		if ( m_hCarriedHostageProp != nullptr )
		{
			CHostageCarriableProp *pHostageProp = static_cast< CHostageCarriableProp* >( m_hCarriedHostageProp.Get() );
			if ( pHostageProp )
			{
				pHostageProp->UpdateVisibility();
			}
		}

		CBaseViewModel *pViewModel = static_cast<CBaseViewModel *>( GetViewModel( 1 ) );
		if ( pViewModel )
		{
			pViewModel->UpdateVisibility();
		}
	}

}

// ConVar debug_test_hats( "debug_test_hats", "1" );

void CCSPlayer::UpdateAddonModels( bool bForce )
{
	static_assert( NUM_ADDON_BITS + NUM_CLIENTSIDE_ADDON_BITS < 32 );
	int iCurAddonBits = m_iAddonBits;

	if ( m_hC4AddonLED && ( IsAnimLODflagSet(ANIMLODFLAG_OUTSIDEVIEWFRUSTUM) || IsDormant() ) )
	{
		RemoveC4Effect( false );
	}
	else if ( !m_hC4AddonLED && !IsAnimLODflagSet(ANIMLODFLAG_OUTSIDEVIEWFRUSTUM) && !IsDormant() && HasC4() )
	{
		for ( CAddonModel &model : m_AddonModels )
		{
			CAddonModel *pModel = &model;

			// if we haven't removed it
			int addonBit = 1<<pModel->m_iAddon;
			if ( pModel->m_hEnt.Get() && addonBit == ADDON_C4 )
			{
				// make sure the c4 has the light on it
				CreateC4Effect( pModel->m_hEnt.Get(), false );
			}
		}
	}

	// If a CS player has a holiday hat then make all hostages wear a holiday hat too
	CCHostage::SetClientSideHoldayHatAddonForAllHostagesAndTheirRagdolls( !!( iCurAddonBits & ADDON_CLIENTSIDE_HOLIDAY_HAT ) );

	// If our player has a ragdoll then apply the holiday hat or other addons to the ragdoll
	if ( CCSRagdoll *pRagdoll = (CCSRagdoll* )m_hRagdoll.Get() )
	{
		pRagdoll->SetRagdollClientSideAddon( iCurAddonBits );

		if ( iCurAddonBits & ADDON_MASK )
			iCurAddonBits &= ~ADDON_MASK; // halloween

		if ( iCurAddonBits & ADDON_CLIENTSIDE_ASSASSINATION_TARGET)
			iCurAddonBits &= ~ADDON_CLIENTSIDE_ASSASSINATION_TARGET; // clean up assassination target mask if we're dead 
	}

	if ( iCurAddonBits & ADDON_CLIENTSIDE_GHOST )
		iCurAddonBits &= ~ADDON_CLIENTSIDE_GHOST; // halloween

	// Don't put addon models on the local player unless in third person.
	if ( IsLocalPlayer( this ) && !CBasePlayer::ShouldDrawLocalPlayer() )
		iCurAddonBits = 0;

	// If a local player is observing this entity in first-person mode, get rid of its addons.
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
		CBasePlayer *pPlayer = CBasePlayer::GetLocalPlayer();
		if ( pPlayer && pPlayer->GetObserverMode() == OBS_MODE_IN_EYE && pPlayer->GetObserverTarget() == this )
			iCurAddonBits = 0;
	}

	for ( auto it = m_AddonModels.begin(); it != m_AddonModels.end(); )
	{
		CAddonModel *pModel = &*it;
		int addonBit = 1<<pModel->m_iAddon;
	
		if ( !pModel || !pModel->m_hEnt || !pModel->m_hEnt->GetMoveParent() || pModel->m_hEnt->GetMoveParent()->IsDormant() )
		{
			if ( addonBit == ADDON_C4 )
			{
				RemoveC4Effect( false );
			}
	
			if ( pModel->m_hEnt.Get() )
			{
				pModel->m_hEnt->ClearCustomMaterials();
				pModel->m_hEnt->Release();
			}
			
			it = m_AddonModels.erase( it );
			iCurAddonBits = 0;
			continue;
		}
		++it;
	}

	if ( bForce )
		iCurAddonBits = 0;

	// Any changes to the attachments we should have?
	if ( !bForce &&
		m_iLastAddonBits == iCurAddonBits &&
		m_iLastPrimaryAddon == m_iPrimaryAddon &&
		m_iLastSecondaryAddon == m_iSecondaryAddon )
	{
		return;
	}

	bool rebuildPistol2Addon = bForce;
	if ( m_iSecondaryAddon == WEAPON_ELITE && ((m_iLastAddonBits ^ iCurAddonBits ) & ADDON_PISTOL) != 0 )
	{
		rebuildPistol2Addon = true;
	}

	bool rebuildPrimaryAddon = (( m_iLastPrimaryAddon != m_iPrimaryAddon ) || bForce );

	m_iLastAddonBits = iCurAddonBits;
	m_iLastPrimaryAddon = m_iPrimaryAddon;
	m_iLastSecondaryAddon = m_iSecondaryAddon;

	// Get rid of any old models.
	for ( auto it = m_AddonModels.begin(); it != m_AddonModels.end(); )
	{
		CAddonModel *pModel = &*it;

		int addonBit = 1<<pModel->m_iAddon;
		if ( !( iCurAddonBits & addonBit ) || (rebuildPistol2Addon && addonBit == ADDON_PISTOL2 ) || ( rebuildPrimaryAddon && addonBit == ADDON_PRIMARY ) )
		{
			if ( addonBit == ADDON_C4 )
			{
				RemoveC4Effect( false );
			}

			if ( pModel->m_hEnt.Get() )
			{
				pModel->m_hEnt->ClearCustomMaterials();
				pModel->m_hEnt->Release();
			}

			it = m_AddonModels.erase( it );
			continue;
		}
		++it;
	}

	// Figure out which models we have now.
	int curModelBits = 0;
	for ( const CAddonModel &model : m_AddonModels )
	{
		curModelBits |= (1<<model.m_iAddon );
	}

	// Add any new models.
	for ( int i=0; i < NUM_ADDON_BITS + NUM_CLIENTSIDE_ADDON_BITS; i++ )
	{
		if ( (iCurAddonBits & (1<<i )) && !( curModelBits & (1<<i) ) )
		{
			// Ok, we're supposed to have this one.
			CreateAddonModel( i );
		}
	}

	// go through again and see if they need any effects
	for ( CAddonModel &model : m_AddonModels )
	{
		CAddonModel *pModel = &model;

		// if we haven't removed it
		int addonBit = 1<<pModel->m_iAddon;
		if ( pModel->m_hEnt.Get() && addonBit == ADDON_C4 )
		{
			// make sure the c4 has the light on it
			CreateC4Effect( pModel->m_hEnt.Get(), false );
		}
	}

	m_bAddonModelsAreOutOfDate = false;
}

void CCSPlayer::RemoveAddonModels()
{
	m_iAddonBits = 0;
	
	if ( m_AddonModels.empty() )
		return;

	//Don't test anything about the addon models, just remove them.
	for ( CAddonModel &model : m_AddonModels )
	{
		CAddonModel *pModel = &model;
		int addonBit = 1<<pModel->m_iAddon;

		if ( addonBit == ADDON_C4 )
		{
			RemoveC4Effect( false );
		}

		if ( pModel->m_hEnt.Get() )
		{
			pModel->m_hEnt->ClearCustomMaterials();
			pModel->m_hEnt->Release();
		}
	}
	m_AddonModels.clear();
}
