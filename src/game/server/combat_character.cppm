// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2008 Valve Corporation
// Copyright (c) Valve Corporation

module;
#include <stddef.h>
#include "studio.h"
#include "animation.h"
#include "bone_setup.h"
#include "datacache/idatacache.h"
#include "eiface.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "vscript/ivscript.h"
#include "baseentity.h"
#include "predictable_entity.h"
#include "vscript_game.h"
#include "igameevents.h"
#include "string_t.h"
#include "declare_class.h"
#include "gamestringpool.h"
#include "vphysics/constraints.h"
#include "bspfile.h"
#include "const.h"
#include "vphysics_interface.h"
#include "props_shared.h"
#include "bone_accessor.h"
#include "vcollide_parse.h"
#include "filesystem.h"
#include "materialsystem/imaterial.h"
#include "BaseAnimatingOverlay.h"
#include "choreoactor.h"
#include "choreoscene.h"
#include "irecipientfilter.h"
#include "engine/IEngineTrace.h"
#include "iservernetworkable.h"
#include "baseplayer_shared.h"
#include "edict.h"
#include "datamap.h"
#include "dt_send.h"
#include "localflexcontroller.h"
#include "shattersurfacetypes.h"
#include "modelentities.h"
#include "cached_file_data.h"
#include "ihandleentity.h"
#include "datamodel/dmattributetypes.h"
#include "vote_controller.h"
#include "dt_recv.h"
#include "worldsize.h"
#include "basecombatweapon_shared.h"
#include "env_debughistory.h"
#include "soundflags.h"
#include "eventlist.h"
#include "bspflags.h"
#include "networkstringtabledefs.h"
#include "ispsharedmemory.h"
#include "stringregistry.h"
#include "vphysics/vehicles.h"
#include "tier2/resourceprecacher.h"
#include "trains.h"
#include <ihltv.h>
#include <ihltvdirector.h>
#include "../../public/responserules/response_types.h"
#include "ai_criteria.h"
#include "responserules/rr_speechconcept.h"
#include "ai_speech.h"
#include "baseentity_shared.h"
#include "game/server/iplayerinfo.h"
#include "input_device.h"
#include "vphysics/player_controller.h"
#include "shareddefs.h"
module ks.server:combat_character;

import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.threadtools;
import ks.tier1.datamanager;
import ks.tier1.exprevaluator;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.game.ai_activity;
import ks.game.shareddefs;
import ks.math.ssequaternion;
import ks.tier1.createinterface;
import ks.game.igamemovement;
import ks.tier1.convar;
import ks.core.types;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.kvpacker;
import ks.tier1.map_ops;
import ks.tier1.strtools;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.core.platform;
import ks.core.wchartypes;
import ks.core.vprof;
import ks.tier1.envelope;
import ks.core.tslist;
import ks.core.logging;
import ks.game.iplayeranimstate;
import ks.math.vector2d;
import ks.game.entitycore;
import ks.math.vmatrix;
import ks.game.postprocess_shared;
import ks.tier1.playerid;
import ks.game.beam_flags;
import ks.core.random;
import ks.tier1.fixed_pool;
import ks.tier1.bitbuf;
import ks.tier1.checksum_crc;
import ks.core.numeric;
import ks.tier1.icvar;
import :animating;
import :core_types;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :flex;
import :physics;
import :shared_defs;
import :weapon_info;

using namespace ::ks::reflect;


//-----------------------------------------------------------------------------
// Purpose: Class handling generic damage modification to & from a player
//-----------------------------------------------------------------------------
class CDamageModifier
{
public:
				CDamageModifier();

	void		AddModifierToEntity( CBaseEntity *pChar );
	void		RemoveModifier();

	void		SetModifier( float flDamageScale );
	float		GetModifier() const;

	void		SetDoneToMe( bool bDoneToMe );
	bool		IsDamageDoneToMe() const;

	CBaseEntity	*GetCharacter() const;

private:
	float							m_flModifier;
	CHandle<CBaseEntity>			m_hEnt;
	bool							m_bDoneToMe;	// True = modifies damage done to the entity, false = damage done by the entity
};






// -------------------------------------
//  Capability Bits
// -------------------------------------

enum Capability_t 
{
	bits_CAP_MOVE_GROUND			= 0x00000001, // walk/run
	bits_CAP_MOVE_JUMP				= 0x00000002, // jump/leap
	bits_CAP_MOVE_FLY				= 0x00000004, // can fly, move all around
	bits_CAP_MOVE_CLIMB				= 0x00000008, // climb ladders
	bits_CAP_MOVE_CRAWL				= 0x00000010, // crawl
	bits_CAP_MOVE_SWIM				= 0x00000020, // navigate in water			// UNDONE - not yet implemented
	bits_CAP_MOVE_SHOOT				= 0x00000040, // tries to shoot weapon while moving
	bits_CAP_SKIP_NAV_GROUND_CHECK	= 0x00000080, // optimization - skips ground tests while computing navigation
	bits_CAP_USE					= 0x00000100, // open doors/push buttons/pull levers
	bits_CAP_NO_LOCAL_NAV_CRAWL		= 0x00000200, // Don't try to crawl when doing local navigation
	bits_CAP_AUTO_DOORS				= 0x00000400, // can trigger auto doors
	bits_CAP_OPEN_DOORS				= 0x00000800, // can open manual doors
	bits_CAP_TURN_HEAD				= 0x00001000, // can turn head, always bone controller 0
	bits_CAP_WEAPON_RANGE_ATTACK1	= 0x00002000, // can do a weapon range attack 1
	bits_CAP_WEAPON_RANGE_ATTACK2	= 0x00004000, // can do a weapon range attack 2
	bits_CAP_WEAPON_MELEE_ATTACK1	= 0x00008000, // can do a weapon melee attack 1
	bits_CAP_WEAPON_MELEE_ATTACK2	= 0x00010000, // can do a weapon melee attack 2
	bits_CAP_INNATE_RANGE_ATTACK1	= 0x00020000, // can do a innate range attack 1
	bits_CAP_INNATE_RANGE_ATTACK2	= 0x00040000, // can do a innate range attack 1
	bits_CAP_INNATE_MELEE_ATTACK1	= 0x00080000, // can do a innate melee attack 1
	bits_CAP_INNATE_MELEE_ATTACK2	= 0x00100000, // can do a innate melee attack 1
	bits_CAP_USE_WEAPONS			= 0x00200000, // can use weapons (non-innate attacks)
	//bits_CAP_STRAFE					= 0x00400000, // strafe ( walk/run sideways)
	bits_CAP_ANIMATEDFACE			= 0x00800000, // has animated eyes/face
	bits_CAP_USE_SHOT_REGULATOR		= 0x01000000, // Uses the shot regulator for range attack1
	bits_CAP_FRIENDLY_DMG_IMMUNE	= 0x02000000, // don't take damage from npc's that are D_LI
	bits_CAP_SQUAD					= 0x04000000, // can form squads
	bits_CAP_DUCK					= 0x08000000, // cover and reload ducking
	bits_CAP_NO_HIT_PLAYER			= 0x10000000, // don't hit players
	bits_CAP_AIM_GUN				= 0x20000000, // Use arms to aim gun, not just body
	bits_CAP_NO_HIT_SQUADMATES		= 0x40000000, // none
	bits_CAP_SIMPLE_RADIUS_DAMAGE	= 0x80000000, // Do not use robust radius damage model on this character.
};

inline constexpr auto bits_CAP_DOORS_GROUP = (bits_CAP_AUTO_DOORS | bits_CAP_OPEN_DOORS);

inline constexpr auto bits_CAP_RANGE_ATTACK_GROUP = (bits_CAP_WEAPON_RANGE_ATTACK1 | bits_CAP_WEAPON_RANGE_ATTACK2);

inline constexpr auto bits_CAP_MELEE_ATTACK_GROUP = (bits_CAP_WEAPON_MELEE_ATTACK1 | bits_CAP_WEAPON_MELEE_ATTACK2);

inline constexpr auto bits_CAP_MOVE_GROUP = (bits_CAP_MOVE_GROUND | bits_CAP_MOVE_JUMP | bits_CAP_MOVE_FLY | bits_CAP_MOVE_CLIMB | bits_CAP_MOVE_CRAWL | bits_CAP_MOVE_SWIM);

const int DEF_RELATIONSHIP_PRIORITY = std::numeric_limits<int>::min();


EXTERN_SEND_TABLE(DT_BaseCombatCharacter);

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CTraceFilterMelee : public CTraceFilterEntitiesOnly
{
public:
	// It does have a base, but we'll never network anything below here..
	DECLARE_CLASS_NOBASE( CTraceFilterMelee );
	
	CTraceFilterMelee( const IHandleEntity *passentity, int collisionGroup, CTakeDamageInfo *dmgInfo, float flForceScale, bool bDamageAnyNPC )
		: m_pPassEnt(passentity), m_collisionGroup(collisionGroup), m_dmgInfo(dmgInfo), m_pHit(nullptr), m_flForceScale(flForceScale), m_bDamageAnyNPC(bDamageAnyNPC)
	{
	}
	
	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask );

public:
	const IHandleEntity *m_pPassEnt;
	int					m_collisionGroup;
	CTakeDamageInfo		*m_dmgInfo;
	CBaseEntity			*m_pHit;
	float				m_flForceScale;
	bool				m_bDamageAnyNPC;
};




// Purpose: Base class for simple projectiles

//=============================================================================
//=============================================================================
class CBaseProjectile : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CBaseProjectile > m_kindStamp{ this };
	DECLARE_CLASS( CBaseProjectile, CBaseAnimating );

public:
	void Touch_Impl( CBaseEntity *pOther );
	void HandleTouch( CBaseEntity *pOther );

	void Think_Impl();
	void HandleThink();

	void Spawn(	char *pszModel,
		const Vector &vecOrigin,
		const Vector &vecVelocity,
		edict_t *pOwner,
		MoveType_t	iMovetype,
		MoveCollide_t nMoveCollide,
		int	iDamage,
		int iDamageType,
		CBaseEntity *pIntendedTarget = nullptr );

	void Precache_Impl( void ) {};

	int	m_iDmg;
	int m_iDmgType;
	EHANDLE m_hIntendedTarget;
};


void ClientActive( edict_t *pEdict, bool bLoadGame );

void ClientFullyConnect( edict_t *pEdict );

void ClientPutInServer( edict_t *pEdict, const char *playername );

void ClientPrecache( void );

// Game specific precaches
void ClientGamePrecache( void );

void Host_Say( edict_t *pEdict, bool teamonly );

inline CBaseViewModel *ToBaseViewModel( CBaseAnimating *pAnim )
{
	if ( pAnim && pAnim->IsViewModel() )
		return static_cast<CBaseViewModel *>(pAnim);
	return nullptr;
}

inline CBaseViewModel *ToBaseViewModel( CBaseEntity *pEntity )
{
	if ( !pEntity )
		return nullptr;
	return ToBaseViewModel(pEntity->GetBaseAnimating());
}






// dt_recv.h for CRecvProxyData, which the recv proxies below are declared with; worldsize.h for the
// MIN/MAX_COORD_INTEGER range DT_Beam sends m_vecOrigin in.

inline constexpr auto MAX_BEAM_WIDTH = 102.3f;

inline constexpr auto MAX_BEAM_SCROLLSPEED = 100.0f;

inline constexpr auto MAX_BEAM_NOISEAMPLITUDE = 64;

inline constexpr auto SF_BEAM_STARTON = 0x0001;

inline constexpr auto SF_BEAM_TOGGLE = 0x0002;

inline constexpr auto SF_BEAM_RANDOM = 0x0004;

inline constexpr auto SF_BEAM_RING = 0x0008;

inline constexpr auto SF_BEAM_SPARKSTART = 0x0010;

inline constexpr auto SF_BEAM_SPARKEND = 0x0020;

inline constexpr auto SF_BEAM_DECALS = 0x0040;

inline constexpr auto SF_BEAM_SHADEIN = 0x0080;

inline constexpr auto SF_BEAM_SHADEOUT = 0x0100;

inline constexpr auto SF_BEAM_TAPEROUT = 0x0200; // Tapers to zero

inline constexpr auto SF_BEAM_TEMPORARY = 0x8000;

inline constexpr auto ATTACHMENT_INDEX_BITS = 5;

inline constexpr auto ATTACHMENT_INDEX_MASK = ((1 << ATTACHMENT_INDEX_BITS) - 1);

// A member annotation lives inside a CNetworkVar() argument list, where a preprocessor directive is
// not allowed, so m_fSpeed's recv proxy has to be declared on both sides. It is defined in the
// client half of beam_shared.cpp.
void RecvProxy_Beam_ScrollSpeed( const CRecvProxyData *pData, void *pStruct, void *pOut );

//-----------------------------------------------------------------------------
// Inline methods
//-----------------------------------------------------------------------------
inline CBaseCombatWeapon *ToBaseCombatWeapon( CBaseEntity *pEntity )
{
	if ( !pEntity )
		return nullptr;
	return pEntity->MyCombatWeaponPointer();
}

#undef DECLARE_ACTTABLE
#undef IMPLEMENT_ACTTABLE

//-----------------------------------------------------------------------------
// For networking this bad boy
//-----------------------------------------------------------------------------
EXTERN_SEND_TABLE( DT_EntityParticleTrailInfo );

class CPredictedViewModel : public CBaseViewModel
{
	[[no_unique_address]] ks::kind_stamp< CPredictedViewModel > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_PredictedViewModel" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CPredictedViewModel, CBaseViewModel );
public:

	DECLARE_NETWORKCLASS();

	CPredictedViewModel( void );
	~CPredictedViewModel( void );
							
	void CalcViewModelLag_Impl( Vector& origin, QAngle& angles, QAngle& original_angles );
	void AddViewModelBob_Impl( CBasePlayer *owner, Vector& eyePosition, QAngle& eyeAngles );
	void ApplyViewModelPitchAndDip( CBasePlayer *owner, Vector& origin, QAngle& angles );

	void CalcViewModelView_Impl( CBasePlayer *owner, const Vector& eyePosition, const QAngle& eyeAngles );

private:
	
};






