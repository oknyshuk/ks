// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2008 Valve Corporation

module;
#include "bone_setup.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "server_class.h"
#include "BaseAnimatingOverlay.h"
#include "predictable_entity.h"
#include "studio.h"
#include "declare_class.h"
#include "choreoactor.h"
#include "choreoscene.h"
#include "irecipientfilter.h"
#include "responserules/response_types.h"
#include "vscript/ivscript.h"
#include "vscript_game.h"
#include "engine/IEngineTrace.h"
#include "iservernetworkable.h"
#include "string_t.h"
#include "vphysics_interface.h"
#include "baseplayer_shared.h"
#include "edict.h"
#include "datamap.h"
#include "dt_send.h"
#include "igameevents.h"
#include "localflexcontroller.h"
#include "eiface.h"
#include "shattersurfacetypes.h"
#include "modelentities.h"
#include "cached_file_data.h"
#include "ihandleentity.h"
#include "datamodel/dmattributetypes.h"
#include "vote_controller.h"
#include "dt_recv.h"
#include "worldsize.h"
#include "baseentity.h"
#include "vphysics/constraints.h"
#include "basecombatweapon_shared.h"
#include "env_debughistory.h"
#include "soundflags.h"
#include "eventlist.h"
#include "bspflags.h"
#include "networkstringtabledefs.h"
#include "bspfile.h"
#include "ispsharedmemory.h"
#include "vcollide_parse.h"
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
#include "const.h"
#include "baseentity_shared.h"
#include "game/server/iplayerinfo.h"
#include "input_device.h"
#include "vphysics/player_controller.h"
#include "shareddefs.h"
// headers the original (pre-split) context of these declarations included
#include <stddef.h>
#include "animation.h"
#include "gamestringpool.h"
#include "props_shared.h"
#include "bone_accessor.h"
#include "materialsystem/imaterial.h"

module ks.server:tempent;

import std;
import ks.tier1.closed_set;
import ks.core.basetypes;
import ks.core.wchartypes;
import ks.math.vector;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.game.ai_activity;
import ks.game.shareddefs;
import ks.game.iplayeranimstate;
import ks.math.compressed_vector;
import ks.math.vector2d;
import ks.core.threadtools;
import ks.core.types;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.math.mathlib;
import ks.game.entitycore;
import ks.tier1.keyvalues;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.kvpacker;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.game.igamemovement;
import ks.core.vprof;
import ks.math.vmatrix;
import ks.game.postprocess_shared;
import ks.core.platform;
import ks.tier1.playerid;
import std.compat;
import ks.game.beam_flags;
import ks.core.random;
import ks.tier1.fixed_pool;
import ks.tier1.envelope;
import ks.core.tslist;
import ks.tier1.bitbuf;
import ks.tier1.checksum_crc;
import ks.math.ssequaternion;
import ks.tier1.map_ops;
import ks.core.numeric;
import ks.tier1.interfaces;
import ks.tier1.exprevaluator;
import ks.tier1.icvar;
import ks.tier1.strtools;
import :cstrike15.player;
import :entity;
import :entity_core;
import :entity_list;
import :gamerules;
import :player;

using namespace ::ks::reflect;


// Shared header file for players

// This is the base class for TEMP ENTITIES that use the 
//  event system to propagate

class CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_BaseTempEntity", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS_NOBASE( CBaseTempEntity );
	DECLARE_SERVERCLASS_NONVIRTUAL();

						CBaseTempEntity( const char *name );
					~CBaseTempEntity( void );

	const char			*GetName( void );

	// Force all derived classes to implement a test
	// The default test, and sending the temp entity: the static type of the object says which class it is
	void				Test( this auto &self, const Vector& current_origin, const QAngle& current_angles ) { self.TestWith( self.GetServerClass(), current_origin, current_angles ); }
	void				Create( this auto &self, IRecipientFilter& filter, float delay = 0.0 ) { self.CreateWith( self.GetServerClass(), filter, delay ); }
	void				TestWith( ServerClass *pClass, const Vector& current_origin, const QAngle& current_angles );
	void				CreateWith( ServerClass *pClass, IRecipientFilter& filter, float delay );

	void				Precache( void );

	// run the Test / Precache of the class of the object (TempEntKinds, tempent_kinds.cppm)
	void				TestDispatch( const Vector& current_origin, const QAngle& current_angles );
	void				PrecacheDispatch( void );

	// the class of the object, set by the constructor of its class
	static constexpr std::uint16_t kNoKind = std::numeric_limits< std::uint16_t >::max();
	std::uint16_t		m_kind = kNoKind;

	CBaseTempEntity		*GetNext( void );

	// Get list of tempentities
	static CBaseTempEntity *GetList( void );

	// Called at startup to allow temp entities to precache any models/sounds that they need
	static void			PrecacheTempEnts( void );

	void NetworkStateChanged() {}	// TE's are sent out right away so we don't track whether state changes or not,
									// but we want to allow CNetworkVars.
	void NetworkStateChanged( void *pVar ) {}

private:
	// Descriptive name, for when running tests
	const char			*m_pszName;

	// Next in chain
	CBaseTempEntity		*m_pNext;

	// ConVars add themselves to this list for the executable. Then ConVarMgr::Init() runs through 
	// all the console variables and registers them.
	static CBaseTempEntity	*s_pTempEntities;
};




//-----------------------------------------------------------------------------
// Purpose: Dispatches a beam ring between two entities
//-----------------------------------------------------------------------------

class CTEBaseBeam : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_BaseBeam", .base = false } ]]
	static constexpr bool ks_class = true;

public:

	DECLARE_CLASS( CTEBaseBeam, CBaseTempEntity );
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
					CTEBaseBeam( const char *name );
	~CTEBaseBeam( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
public:
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nModelIndex{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nHaloIndex{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nStartFrame{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nFrameRate{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = 0.0, .high = 25.6 } ]] ks::net::var< float > m_fLife{ this };
	[[= ks::reflect::Net{ .bits = 10, .low = 0.0, .high = 128.0 } ]] ks::net::var< float > m_fWidth{ this };
	[[= ks::reflect::Net{ .bits = 10, .low = 0.0, .high = 128.0 } ]] ks::net::var< float > m_fEndWidth{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nFadeLength{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = 0.0, .high = 64.0 } ]] ks::net::var< float > m_fAmplitude{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > r{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > g{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > b{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > a{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nSpeed{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nFlags{ this };
};

EXTERN_SEND_TABLE(DT_BaseBeam);

class CBaseTempEntity;

class CTEParticleSystem : public CBaseTempEntity
{
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CTEParticleSystem();
private:
	[[= ks::reflect::NetTable{ .name = "DT_TEParticleSystem" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEParticleSystem, CBaseTempEntity );
	DECLARE_SERVERCLASS_NONVIRTUAL();

	CTEParticleSystem(const char *pName) : BaseClass(pName)
	{
		m_vecOrigin.GetForModify().Init();
	}

	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .index = 2 } ]]  [[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .index = 1 } ]]  [[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .index = 0 } ]] ks::net::vec_xyz< Vector > m_vecOrigin{ this };
};


//-----------------------------------------------------------------------------
// Purpose: A server object that is used to test all registered temp entities
//-----------------------------------------------------------------------------
class CTempEntTester : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CTempEntTester > m_kindStamp{ this };
public:
	DECLARE_CLASS( CTempEntTester, CPointEntity );

	void				Spawn_Impl( void );
	void				Think_Impl( void );

	static	CBaseEntity *Create( const Vector &vecOrigin, const QAngle &vecAngles, const char *lifetime, const char *single_te );
private:
	// Current temp entity to test
	CBaseTempEntity		*m_pCurrent;

	// Lifetime
	float				m_fLifeTime;

	char				m_szClass[ 64 ];
};

inline constexpr auto AE_TYPE_SERVER = ( 1 << 0 );

inline constexpr auto AE_TYPE_SCRIPTED = ( 1 << 1 ); // see scriptevent.h

inline constexpr auto AE_TYPE_SHARED = ( 1 << 2 );

inline constexpr auto AE_TYPE_WEAPON = ( 1 << 3 );

inline constexpr auto AE_TYPE_CLIENT = ( 1 << 4 );

inline constexpr auto AE_TYPE_FACEPOSER = ( 1 << 5 );

inline constexpr auto AE_NOT_AVAILABLE = -1;

typedef enum
{
	AE_INVALID = -1,			// So we have something more succint to check for than '-1'
	AE_EMPTY,
	AE_NPC_LEFTFOOT, // #define	NPC_EVENT_LEFTFOOT			2050
	AE_NPC_RIGHTFOOT, // #define NPC_EVENT_RIGHTFOOT			2051
	AE_NPC_BODYDROP_LIGHT, //#define NPC_EVENT_BODYDROP_LIGHT	2001
	AE_NPC_BODYDROP_HEAVY, //#define NPC_EVENT_BODYDROP_HEAVY	2002
	AE_NPC_SWISHSOUND, //#define NPC_EVENT_SWISHSOUND		2010
	AE_NPC_180TURN, //#define NPC_EVENT_180TURN			2020
	AE_NPC_ITEM_PICKUP, //#define NPC_EVENT_ITEM_PICKUP					2040
	AE_NPC_WEAPON_DROP, //#define NPC_EVENT_WEAPON_DROP					2041
	AE_NPC_WEAPON_SET_SEQUENCE_NAME, //#define NPC_EVENT_WEAPON_SET_SEQUENCE_NAME		2042
	AE_NPC_WEAPON_SET_SEQUENCE_NUMBER, //#define NPC_EVENT_WEAPON_SET_SEQUENCE_NUMBER	2043
	AE_NPC_WEAPON_SET_ACTIVITY, //#define NPC_EVENT_WEAPON_SET_ACTIVITY			2044
	AE_NPC_HOLSTER,
	AE_NPC_DRAW,
	AE_NPC_WEAPON_FIRE,

	AE_CL_PLAYSOUND, // #define CL_EVENT_SOUND				5004	// Emit a sound 
	AE_SV_PLAYSOUND,
	AE_CL_STOPSOUND,

	AE_START_SCRIPTED_EFFECT,
	AE_STOP_SCRIPTED_EFFECT,

	AE_CLIENT_EFFECT_ATTACH,
	
	AE_MUZZLEFLASH,			// Muzzle flash from weapons held by the player
	AE_NPC_MUZZLEFLASH,		// Muzzle flash from weapons held by NPCs
	
	AE_THUMPER_THUMP,		//Thumper Thump!
	AE_AMMOCRATE_PICKUP_AMMO,	//Ammo crate pick up ammo!

	AE_NPC_RAGDOLL,

	AE_NPC_ADDGESTURE,
	AE_NPC_RESTARTGESTURE,

	AE_NPC_ATTACK_BROADCAST,

	AE_NPC_HURT_INTERACTION_PARTNER,
	AE_NPC_SET_INTERACTION_CANTDIE,

	AE_SV_DUSTTRAIL,

	AE_CL_CREATE_PARTICLE_EFFECT,
	AE_CL_STOP_PARTICLE_EFFECT,
	AE_CL_ADD_PARTICLE_EFFECT_CP,
	AE_CL_CREATE_PARTICLE_BRASS,

	AE_RAGDOLL,

	AE_CL_ENABLE_BODYGROUP,
	AE_CL_DISABLE_BODYGROUP,
	AE_CL_BODYGROUP_SET_VALUE,
	AE_CL_BODYGROUP_SET_VALUE_CMODEL_WPN,

	AE_CL_BODYGROUP_SET_TO_CLIP,	// Updates the value of bodygroup 1 to the number of bullets in m_iClip1
	AE_CL_BODYGROUP_SET_TO_NEXTCLIP,	// Updates the value of bodygroup 1 to the number of bullets that can be reloaded next

	AE_CL_HIDE_SILENCER,
	AE_CL_ATTACH_SILENCER_COMPLETE,
	AE_CL_SHOW_SILENCER,
	AE_CL_DETACH_SILENCER_COMPLETE,

	AE_CL_EJECT_MAG, // Create a physical magazine to drop in the world and hide the fake-animated one
	AE_CL_EJECT_MAG_UNHIDE, //Unhide the non-physical mag that AE_CL_EJECT_MAG hid

	AE_WPN_PRIMARYATTACK,	// Used by weapons that want their primary attack to occur during an attack anim (i.e. grenade throwing)
	AE_WPN_INCREMENTAMMO,

	AE_WPN_HIDE,		// Used to hide player weapons
	AE_WPN_UNHIDE,		// Used to unhide player weapons

	AE_WPN_PLAYWPNSOUND,	// Play a weapon sound from the weapon script file

	AE_WPN_COMPLETE_RELOAD,	// the event that fires when a weapon has completed a gun reload visually according to the animation

	// Alien Swarm Infested shared events
	AE_ASW_FOOTSTEP,		// asw, played as each foot steps down
	AE_MARINE_FOOTSTEP,
	AE_MARINE_RELOAD_SOUND_A,	// anim event fired reloading sound
	AE_MARINE_RELOAD_SOUND_B,	// anim event fired reloading sound
	AE_MARINE_RELOAD_SOUND_C,	// anim event fired reloading sound
	AE_REMOVE_CLIENT_AIM,	// asw, removes this entity from the client autoaim list

	AE_MELEE_DAMAGE,
	AE_MELEE_START_COLLISION_DAMAGE,
	AE_MELEE_STOP_COLLISION_DAMAGE,
	AE_SCREEN_SHAKE,
	AE_START_DETECTING_COMBO,
	AE_STOP_DETECTING_COMBO,
	AE_COMBO_TRANSITION,
	AE_ALLOW_MOVEMENT,
	AE_SKILL_EVENT,				// marine skill event triggered (event options describes the skill)

	AE_TUG_INCAP,

	AE_CLIENT_EJECT_BRASS,

	AE_BEGIN_TAUNT_LOOP,

	AE_CL_SET_STATTRAK_GLOW,

	AE_WPN_CZ_DUMP_CURRENT_MAG,
	AE_WPN_CZ_UPDATE_BODYGROUP,

	AE_WPN_CLIP_TO_POSEPARAM,
	AE_WPN_NEXTCLIP_TO_POSEPARAM,
	AE_WPN_EMPTYSHOTS_TO_POSEPARAM,

	LAST_SHARED_ANIMEVENT,
} Animevent;

typedef struct evententry_s evententry_t;

//=========================================================
//=========================================================
extern void EventList_Init( void );

extern void EventList_Free( void );

extern bool EventList_RegisterSharedEvent( const char *pszEventName, int iEventIndex, int iType = 0 );

extern Animevent EventList_RegisterPrivateEvent( const char *pszEventName );

extern int EventList_IndexForName( const char *pszEventName );

extern const char *EventList_NameForIndex( int iEventIndex );

Animevent EventList_RegisterPrivateEvent( const char *pszEventName );

// This macro guarantees that the names of each event and the constant used to
// reference it in the code are identical.

// Implemented in shared code
extern void EventList_RegisterSharedEvents( void );

extern int EventList_GetEventType( int eventIndex );




