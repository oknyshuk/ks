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
module ks.server:logic;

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
import :game_system;
import :shared_defs;

using namespace ::ks::reflect;


//-----------------------------------------------------------------------------
// Purpose: Used to relay outputs/inputs from the events to the world and vice versa
//-----------------------------------------------------------------------------
class CLogicEventListener : public CLogicalEntity, public CGameEventListener
{
	[[no_unique_address]] ks::kind_stamp< CLogicEventListener > m_kindStamp{ this };
	DECLARE_CLASS( CLogicEventListener, CLogicalEntity );
	DECLARE_DATADESC();

public:
	// FIXME: Subclass

	void Spawn_Impl( void );
	void FireGameEvent( IGameEvent *event );
	
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void	InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void	InputDisable( inputdata_t &inputdata );

private:

	[[= ks::reflect::Key{ .name = "EventName" } ]] string_t	m_iszEventName;
	[[= ks::reflect::Key{ .name = "IsEnabled" } ]] bool		m_bIsEnabled;
	[[= ks::reflect::Key{ .name = "TeamNum" } ]] int			m_nTeam;
	[[= ks::reflect::Key{ .name = "FetchEventData" } ]] bool		m_bFetchEventData;

	[[= ks::reflect::Key{ .name = "OnEventFired" } ]] COutputEvent m_OnEventFired;

};

//-----------------------------------------------------------------------------
// Purpose: Used to relay outputs/inputs from the events to the world and vice versa
//-----------------------------------------------------------------------------
class CLogicEventListenerItemEquip : public CLogicEventListener
{
	[[no_unique_address]] ks::kind_stamp< CLogicEventListenerItemEquip > m_kindStamp{ this };
	DECLARE_CLASS( CLogicEventListenerItemEquip, CLogicEventListener );
	DECLARE_DATADESC();

public:
	CLogicEventListenerItemEquip() { SetGameEventHandler( this ); }

	void Spawn_Impl( void );
	void FireGameEvent( IGameEvent *event );

	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void	InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void	InputDisable( inputdata_t &inputdata );

private:
	[[= ks::reflect::Key{ .name = "IsEnabled" } ]] bool		m_bIsEnabled;
	[[= ks::reflect::Key{ .name = "TeamNum" } ]] int			m_nTeam;
	[[= ks::reflect::Key{ .name = "WeaponClassname" } ]] string_t	m_szWeaponClassname;
	[[= ks::reflect::Key{ .name = "WeaponType" } ]] int			m_nWeaponType;

	[[= ks::reflect::Key{ .name = "OnEventFired" } ]] COutputEvent m_OnEventFired;
};





inline constexpr auto NUM_RANDOM_OUTPUTS = 8;

class CLogicRandomOutputs : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CLogicRandomOutputs > m_kindStamp{ this };
public:
	DECLARE_CLASS( CLogicRandomOutputs, CLogicalEntity );

	CLogicRandomOutputs();

	void Activate_Impl();
	void Think_Impl();
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );

	// Input handlers
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EnableRefire", .type = FIELD_VOID } ]] void InputEnableRefire( inputdata_t &inputdata );  // Private input handler, not in FGD
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Trigger", .type = FIELD_VOID } ]] void InputTrigger( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "CancelPending", .type = FIELD_VOID } ]] void InputCancelPending( inputdata_t &inputdata );

	DECLARE_DATADESC();

	// Outputs
	[[= ks::reflect::Key{ .name = "OnTrigger1", .index = 0 } ]] [[= ks::reflect::Key{ .name = "OnTrigger2", .index = 1 } ]] [[= ks::reflect::Key{ .name = "OnTrigger3", .index = 2 } ]] [[= ks::reflect::Key{ .name = "OnTrigger4", .index = 3 } ]] [[= ks::reflect::Key{ .name = "OnTrigger5", .index = 4 } ]] [[= ks::reflect::Key{ .name = "OnTrigger6", .index = 5 } ]] [[= ks::reflect::Key{ .name = "OnTrigger7", .index = 6 } ]] [[= ks::reflect::Key{ .name = "OnTrigger8", .index = 7 } ]] COutputEvent m_Output[ NUM_RANDOM_OUTPUTS ];
	[[= ks::reflect::Key{ .name = "OnSpawn" } ]] COutputEvent m_OnSpawn;

	float m_flOnTriggerChance[ NUM_RANDOM_OUTPUTS ];
	
private:

	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool m_bDisabled;
	bool m_bWaitForRefire;			// Set to disallow a refire while we are waiting for our outputs to finish firing.
};




class CLogicRelay : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CLogicRelay > m_kindStamp{ this };
public:
	DECLARE_CLASS( CLogicRelay, CLogicalEntity );

	CLogicRelay();

	void Activate_Impl();
	void Think_Impl();

	// Input handlers
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EnableRefire", .type = FIELD_VOID } ]] void InputEnableRefire( inputdata_t &inputdata );  // Private input handler, not in FGD
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Trigger", .type = FIELD_VOID } ]] void InputTrigger( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "CancelPending", .type = FIELD_VOID } ]] void InputCancelPending( inputdata_t &inputdata );

	DECLARE_DATADESC();

	// Outputs
	[[= ks::reflect::Key{ .name = "OnTrigger" } ]] COutputEvent m_OnTrigger;
	[[= ks::reflect::Key{ .name = "OnSpawn" } ]] COutputEvent m_OnSpawn;
	
private:

	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool m_bDisabled;
	bool m_bWaitForRefire;			// Set to disallow a refire while we are waiting for our outputs to finish firing.
};


class CPointTemplate;

// Use the filter so you can prevent certain entities from being created out of the map.
// CSPort does this when restarting rounds. It wants to reload most entities from the map, but certain
// entities like the world entity need to be left intact.
void MapEntity_ParseAllEntities( const char *pMapData, MapEntityFilterRef pFilter = nullptr, bool bActivateEntities=false );

const char *MapEntity_ParseEntity( CBaseEntity *&pEntity, const char *pEntData, MapEntityFilterRef pFilter );

void MapEntity_PrecacheEntity( const char *pEntData, int &nStringSize );

inline constexpr auto SF_PLAYEREQUIP_USEONLY = 0x0001;

inline constexpr auto SF_PLAYEREQUIP_STRIPFIRST = 0x0002;

inline constexpr auto SF_PLAYEREQUIP_ONLYSTRIPSAME = 0x0004;

inline constexpr auto MAX_EQUIP = 32;

class CGamePlayerEquip : public CRulePointEntity
{
	[[no_unique_address]] ks::kind_stamp< CGamePlayerEquip > m_kindStamp{ this };
	DECLARE_DATADESC();

	public:
	DECLARE_CLASS( CGamePlayerEquip, CRulePointEntity );

	//inputs
	[[= ks::reflect::Input{ .name = "TriggerForAllPlayers", .type = FIELD_VOID } ]] void		InputTriggerForAllPlayers( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TriggerForActivatedPlayer", .type = FIELD_STRING } ]] void		InputTriggerForActivatedPlayer( inputdata_t &inputdata );

	using BaseClass::KeyValue_Impl;
	bool		KeyValue_Impl( const char *szKeyName, const char *szValue );
	void		TriggerForAllPlayers( void );
	void		TriggerForActivatedPlayer( CBasePlayer *pPlayer, const char *szWeapon );
	void		Touch_Impl( CBaseEntity *pOther );
	void		Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	inline bool	UseOnly( void ) { return ( m_spawnflags & SF_PLAYEREQUIP_USEONLY ) ? true : false; }
	inline bool	StripFirst( void ) { return ( m_spawnflags & SF_PLAYEREQUIP_STRIPFIRST ) ? true : false; }
	inline bool	OnlyStripSameWeaponType( void ) { return ( m_spawnflags & SF_PLAYEREQUIP_ONLYSTRIPSAME ) ? true : false; }

	private:

	void		EquipPlayer( CBaseEntity *pPlayer, const char *szWeapon = nullptr );

	string_t	m_weaponNames[MAX_EQUIP];
	int			m_weaponCount[MAX_EQUIP];
};



// Phys prop spawnflags
inline constexpr auto SF_PHYSPROP_START_ASLEEP = 0x000001;

inline constexpr auto SF_PHYSPROP_DONT_TAKE_PHYSICS_DAMAGE = 0x000002; // this prop can't be damaged by physics collisions

inline constexpr auto SF_PHYSPROP_DEBRIS = 0x000004;

inline constexpr auto SF_PHYSPROP_MOTIONDISABLED = 0x000008; // motion disabled at startup (flag only valid in spawn - motion can be enabled via input)

inline constexpr auto SF_PHYSPROP_TOUCH = 0x000010; // can be 'crashed through' by running player (plate glass)

inline constexpr auto SF_PHYSPROP_PRESSURE = 0x000020; // can be broken by a player standing on it

inline constexpr auto SF_PHYSPROP_ENABLE_ON_PHYSCANNON = 0x000040; // enable motion only if the player grabs it with the physcannon

inline constexpr auto SF_PHYSPROP_NO_ROTORWASH_PUSH = 0x000080; // The rotorwash doesn't push these

inline constexpr auto SF_PHYSPROP_ENABLE_PICKUP_OUTPUT = 0x000100; // If set, allow the player to +USE this for the purposes of generating an output

inline constexpr auto SF_PHYSPROP_PREVENT_PICKUP = 0x000200; // If set, prevent +USE/Physcannon pickup of this prop

inline constexpr auto SF_PHYSPROP_PREVENT_PLAYER_TOUCH_ENABLE = 0x000400; // If set, the player will not cause the object to enable its motion when bumped into

inline constexpr auto SF_PHYSPROP_HAS_ATTACHED_RAGDOLLS = 0x000800; // Need to remove attached ragdolls on enable motion/etc

inline constexpr auto SF_PHYSPROP_FORCE_TOUCH_TRIGGERS = 0x001000; // Override normal debris behavior and respond to triggers anyway

inline constexpr auto SF_PHYSPROP_FORCE_SERVER_SIDE = 0x002000; // Force multiplayer physics object to be serverside

inline constexpr auto SF_PHYSPROP_RADIUS_PICKUP = 0x004000; // For Xbox, makes small objects easier to pick up by allowing them to be found

inline constexpr auto SF_PHYSPROP_DISABLE_MOTION_ON_FREEZE = 0x010000; // Phys prop disables motion the first time it comes to rest

inline constexpr auto SF_PHYSPROP_ALWAYS_PICK_UP = 0x100000; // Physcannon can always pick this up, no matter what mass or constraints may apply.

inline constexpr auto SF_PHYSPROP_NO_COLLISIONS = 0x200000; // Don't enable collisions on spawn

inline constexpr auto SF_PHYSPROP_IS_GIB = 0x400000; // Limit # of active gibs

// Any barrel farther away than this is ignited rather than exploded.

// ParsePropData returns
enum
{
	PARSE_SUCCEEDED,					// Parsed propdata. Prop must be a prop_physics.
	PARSE_SUCCEEDED_ALLOWED_STATIC,		// Parsed propdata. Prop allowed to be prop_physics or prop_dynamic/prop_static.
	PARSE_FAILED_NO_DATA,				// Parse failed, no propdata in model. Prop must be prop_dynamic/prop_static.
	PARSE_FAILED_BAD_DATA,				// Parse failed, found propdata but it had bad data.
};

struct template_t
{
	int			iTemplateIndex;
	VMatrix		matEntityToTemplate;

	DECLARE_SIMPLE_DATADESC();
};

void PrecachePointTemplates();

//-----------------------------------------------------------------------------

void ScriptInstallPreSpawnHook();

bool ScriptPreInstanceSpawn( CScriptScope *pScriptScope, CBaseEntity *pChild, string_t iszKeyValueData );

void ScriptPostSpawn( CScriptScope *pScriptScope, CBaseEntity **ppEntities, int nEntities );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CPointTemplate : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointTemplate > m_kindStamp{ this };
	DECLARE_CLASS( CPointTemplate, CLogicalEntity );
public:
	DECLARE_DATADESC();

	void	Spawn_Impl( void );
	void	Precache_Impl();

	// Template initialization
	void			StartBuildingTemplates( void );
	void			FinishBuildingTemplates( void );

	// Template Entity accessors
	int				GetNumTemplateEntities( void );
	CBaseEntity		*GetTemplateEntity( int iTemplateNumber );
	void			AddTemplate( CBaseEntity *pEntity, const char *pszMapData, int nLen );
	bool			ShouldRemoveTemplateEntities( void );
	bool			AllowNameFixup();

	// Templates accessors
	int				GetNumTemplates( void );
	int				GetTemplateIndexForTemplate( int iTemplate );

	// Template instancing
	bool			CreateInstance( const Vector &vecOrigin, const QAngle &vecAngles, std::vector< CBaseEntity* > *pEntities, CBaseEntity *pEntityMaker = nullptr, bool bCreateTime = false );
	void			CreationComplete( const std::vector< CBaseEntity* > &entities );

	// Inputs
	[[= ks::reflect::Input{ .name = "ForceSpawn", .type = FIELD_VOID } ]] void			InputForceSpawn( inputdata_t &inputdata );

	void PerformPrecache();

private:
	[[= ks::reflect::Key{ .name = "Template16", .index = 15 } ]] [[= ks::reflect::Key{ .name = "Template15", .index = 14 } ]] [[= ks::reflect::Key{ .name = "Template14", .index = 13 } ]] [[= ks::reflect::Key{ .name = "Template13", .index = 12 } ]] [[= ks::reflect::Key{ .name = "Template12", .index = 11 } ]] [[= ks::reflect::Key{ .name = "Template11", .index = 10 } ]] [[= ks::reflect::Key{ .name = "Template10", .index = 9 } ]] [[= ks::reflect::Key{ .name = "Template09", .index = 8 } ]] [[= ks::reflect::Key{ .name = "Template08", .index = 7 } ]] [[= ks::reflect::Key{ .name = "Template07", .index = 6 } ]] [[= ks::reflect::Key{ .name = "Template06", .index = 5 } ]] [[= ks::reflect::Key{ .name = "Template05", .index = 4 } ]] [[= ks::reflect::Key{ .name = "Template04", .index = 3 } ]] [[= ks::reflect::Key{ .name = "Template03", .index = 2 } ]] [[= ks::reflect::Key{ .name = "Template02", .index = 1 } ]] [[= ks::reflect::Key{ .name = "Template01", .index = 0 } ]] string_t						m_iszTemplateEntityNames[MAX_NUM_TEMPLATES];

	// List of map entities this template targets. Built inside our Spawn().
	// It's only valid between Spawn() & Activate(), because the map entity parsing
	// code removes all the entities in it once it finishes turning them into templates.
	std::vector< CBaseEntity * >		m_hTemplateEntities;

	// List of templates, generated from our template entities.
	std::vector< template_t >		m_hTemplates;

	[[= ks::reflect::Key{ .name = "OnEntitySpawned" } ]] COutputEvent					m_pOutputOnSpawned;
};


// Each game DLL can instantiate these to register types of entities it can create
// for the entity stress test.
typedef CBaseEntity* (*StressEntityFn)();	// Function to create an entity for the stress test.
class CStressEntityReg
{
public:

							CStressEntityReg( StressEntityFn fn );

	static CStressEntityReg*GetListHead()	{ return s_pHead; }
	CStressEntityReg*		GetNext()		{ return m_pNext; }
	StressEntityFn			GetFn()			{ return m_pFn; }

private:
	static CStressEntityReg	*s_pHead;	// List of all CStressEntityReg's.
	CStressEntityReg		*m_pNext;
	StressEntityFn			m_pFn;
};

// Helper function for the functions that create the stress entities.
// Moves the entity to a random place in the level and returns the entity.
CBaseEntity*	MoveToRandomSpot( CBaseEntity *pEnt );

Vector			GetRandomSpot();


// Purpose: Shared data definition file for touch links


// Purpose: Definition of the info_remarkable entity.
//			This entity is a quick and dirty hack to provide writers
//			with some kind of object that characters can remark upon.
//			It is not performant, because it relies upon each character
//			polling over each of these for visibility.  A better approach
//			will be an object that is notified by the engine when it is within
//			a character's view.

class CInfoRemarkable : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CInfoRemarkable > m_kindStamp{ this };
public:
	DECLARE_CLASS( CInfoRemarkable, CPointEntity );
	DECLARE_DATADESC();
	typedef std::vector< CInfoRemarkable * > tRemarkableList;
	static tRemarkableList *GetListOfAllThatIsRemarkable( void );

	~CInfoRemarkable();
	void	Spawn_Impl( void );
	inline void ResetCount( void ) { m_iTimesRemarkedUpon = 0; } // reset the number of times commented upon (eg at map restart)
	
	inline const char *GetRemarkContext( void ) const
		{ return m_szRemarkContext.ToCStr();	}

	int m_iTimesRemarkedUpon;

//FIX protected:
	[[= ks::reflect::Key{ .name = "contextsubject" } ]] string_t	m_szRemarkContext;
};
