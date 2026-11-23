// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "declare_class.h"
#include "eiface.h"
#include "igameevents.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "util.h"
#include "bspfile.h"
#include "reflect_annotations.h"
#include "string_t.h"
#include "dlight.h"
#include "dt_send.h"
#include "tier2/resourceprecacher.h"
#include "ai_criteria.h"
#include "basecombatweapon_shared.h"
#include "edict.h"
#include "shareddefs.h"
#include "collisionutils.h"
#include "datacache/imdlcache.h"
#include "worldsize.h"
#include "basehandle.h"
module ks.server:doors_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.wchartypes;
import ks.tier1.strtools;
import ks.tier1.createinterface;
import ks.core.color;
import ks.core.types;
import ks.core.vprof;
import ks.game.precipitation_shared;
import ks.math.ssemath;
import ks.tier1.convar;
import ks.tier1.small_vector;
import ks.tier1.registry;
import ks.tier1.iconvar;
import ks.core.platform;
import ks.core.scratcharena;
import ks.game.entity_cast;
import ks.math.vector2d;
import ks.tier1.generichash;
import ks.tier1.vector_ops;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
import :cstrike15.bot.bot;
import :cstrike15.bot.cs_bot;
import :cstrike15.gamerules;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapons;
import :econ.econ_item_schema_minimal;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :entity_list;
import :env;
import :flex;
import :functors;
import :game_system;
import :gamerules;
import :logic;
import :nav;
import :phys_objects;
import :physics;
import :player;
import :props;
import :reflect_fields;
import :shared_defs;
import :sharedvar;
import :sound;
import :tempent;
import :triggers;
import :vscript_glue;
import :weapon_info;

inline constexpr auto NUM_DL_EXPONENT_BITS = 8;

inline constexpr auto MIN_DL_EXPONENT_VALUE = -((1 << (NUM_DL_EXPONENT_BITS-1)) - 1);

inline constexpr auto MAX_DL_EXPONENT_VALUE = ((1 << (NUM_DL_EXPONENT_BITS-1)) - 1);

class CRespawnEntitiesFilter
{
public:
	bool ShouldCreateEntity( const char *pClassname )
	{
		// Create everything but the world
		return V_stricmp( pClassname, "worldspawn" ) != 0;
	}

	CBaseEntity* CreateNextEntity( const char *pClassname )
	{
		return CreateEntityByName( pClassname );
	}
};

class CAimTargetManager;
extern CAimTargetManager g_AimManager;

extern CNotifyList g_NotifyList;

class CPostClientMessageManager;
extern CPostClientMessageManager g_PostClientManager;

class CSimThinkManager;
extern CSimThinkManager g_SimThinkManager;

class CEntityTouchManager;
extern CEntityTouchManager g_TouchManager;

void SceneManager_ClientActive( CBasePlayer *player );

extern CBaseEntityClassList *s_pClassLists;

struct simthinkentry_t
{
	unsigned short	entEntry;
	unsigned short	unused0;
	int				nextThinkTick;
};

// The entity classes of doors.cpp (their members are defined there), visible to :entity_kinds.
class CAimTargetManager
{
public:
	~CAimTargetManager();
private:
public:
	// Called by CEntityListSystem
	void LevelInitPreEntity() 
	{ 
		gEntList.AddListenerEntity( this );
		Clear(); 
	}
	void LevelShutdownPostEntity()
	{
		gEntList.RemoveListenerEntity( this );
		Clear();
	}

	void Clear() 
	{ 
		m_targetList.clear(); m_targetList.shrink_to_fit(); 
	}

	void ForceRepopulateList()
	{
		Clear();

		CBaseEntity *pEnt = gEntList.FirstEnt();

		while( pEnt )
		{
			if( ShouldAddEntity(pEnt) )
				AddEntity(pEnt);

			pEnt = gEntList.NextEnt( pEnt );
		}
	}
	
	bool ShouldAddEntity( CBaseEntity *pEntity )
	{
		return ((pEntity->GetFlags() & FL_AIMTARGET) != 0);
	}

	// entity listener (gEntList.AddListenerEntity)
	void OnEntityCreated( CBaseEntity *pEntity ) {}
	void OnEntitySpawned( CBaseEntity *pEntity )
	{
		if ( ShouldAddEntity( pEntity ) )
		{
			RemoveEntity( pEntity );
			AddEntity( pEntity );
		}
	}
	void OnEntityDeleted( CBaseEntity *pEntity )
	{
		if ( !(pEntity->GetFlags() & FL_AIMTARGET) )
			return;
		RemoveEntity(pEntity);
	}
	void AddEntity( CBaseEntity *pEntity )
	{
		if ( pEntity->IsMarkedForDeletion() )
			return;
		m_targetList.push_back( pEntity );
	}
	void RemoveEntity( CBaseEntity *pEntity )
	{
		int index = ks::find_index( m_targetList, pEntity );
		if ( ks::is_valid_index( m_targetList, index ) )
		{
			ks::swap_remove( m_targetList, index );
		}
	}

	int ListCount() { return std::ssize( m_targetList ); }
	int ListCopy( CBaseEntity *pList[], int listMax )
	{
		int count = std::min(listMax, ListCount() );
		std::memcpy( pList, m_targetList.data(), sizeof(CBaseEntity *) * count );
		return count;
	}
	CBaseEntity *ListElement( int iIndex )
	{
		return m_targetList[iIndex];
	}

private:
	std::vector< CBaseEntity * >	m_targetList;
};

class CSimThinkManager
{
public:
	~CSimThinkManager();
private:
public:
	CSimThinkManager()
	{
		Clear();
	}
	void Clear()
	{
		m_simThinkList.clear(); m_simThinkList.shrink_to_fit();
		for ( int i = 0; i < std::size( m_entinfoIndex ); i++ )
		{
			m_entinfoIndex[i] = 0xFFFF;
		}
	}
	void LevelInitPreEntity()
	{
		gEntList.AddListenerEntity( this );
	}

	void LevelShutdownPostEntity()
	{
		gEntList.RemoveListenerEntity( this );
		Clear();
	}

	void OnEntityCreated( CBaseEntity *pEntity )
	{
	}
	void OnEntityDeleted( CBaseEntity *pEntity )
	{
		RemoveEntinfoIndex( pEntity->GetRefEHandle().GetEntryIndex() );
	}

	void RemoveEntinfoIndex( int index )
	{
		int listHandle = m_entinfoIndex[index];
		// If this guy is in the active list, remove him
		if ( listHandle != 0xFFFF )
		{
			contract_assert( m_simThinkList[listHandle].entEntry == index );
			ks::swap_remove( m_simThinkList, listHandle );
			m_entinfoIndex[index] = 0xFFFF;
			
			// fast remove shifted someone, update that someone
			if ( listHandle < std::ssize( m_simThinkList ) )
			{
				m_entinfoIndex[m_simThinkList[listHandle].entEntry] = listHandle;
			}
		}
	}
	int ListCount()
	{
		return std::ssize( m_simThinkList );
	}

	int ListCopy( CBaseEntity *pList[], int listMax )
	{
		int count = std::min(listMax, ListCount());
		int out = 0;
		for ( int i = 0; i < count; i++ )
		{
			// only copy out entities that will simulate or think this frame
			if ( m_simThinkList[i].nextThinkTick <= gpGlobals->tickcount )
			{
				contract_assert( m_simThinkList[i].nextThinkTick>=0 );
				int entinfoIndex = m_simThinkList[i].entEntry;
				const CEntInfo *pInfo = gEntList.GetEntInfoPtrByIndex( entinfoIndex );
				if ( !pInfo->m_pEntity )
					continue;
				pList[out] = (CBaseEntity *)pInfo->m_pEntity;
				contract_assert( m_simThinkList[i].nextThinkTick==0 || pList[out]->GetFirstThinkTick()==m_simThinkList[i].nextThinkTick );
				out++;
			}
		}

		return out;
	}

	void EntityChanged( CBaseEntity *pEntity )
	{
		// might change after deletion, don't put back into the list
		if ( pEntity->IsMarkedForDeletion() )
			return;
		
		const CBaseHandle &eh = pEntity->GetRefEHandle();
		if ( !eh.IsValid() )
			return;

		int index = eh.GetEntryIndex();
		if ( pEntity->IsEFlagSet( EFL_NO_THINK_FUNCTION ) && pEntity->IsEFlagSet( EFL_NO_GAME_PHYSICS_SIMULATION ) )
		{
			RemoveEntinfoIndex( index );
		}
		else
		{
			// already in the list? (had think or sim last time, now has both - or had both last time, now just one)
			if ( m_entinfoIndex[index] == 0xFFFF )
			{
				m_entinfoIndex[index] = std::ssize( m_simThinkList ); m_simThinkList.emplace_back();
				m_simThinkList[m_entinfoIndex[index]].entEntry = (unsigned short)index;
				m_simThinkList[m_entinfoIndex[index]].nextThinkTick = 0;
				if ( pEntity->IsEFlagSet(EFL_NO_GAME_PHYSICS_SIMULATION) )
				{
					m_simThinkList[m_entinfoIndex[index]].nextThinkTick = pEntity->GetFirstThinkTick();
					contract_assert( m_simThinkList[m_entinfoIndex[index]].nextThinkTick>=0 );
				}
			}
			else
			{
				contract_assert( m_simThinkList[m_entinfoIndex[index]].entEntry == index );
				// updating existing entry - if no sim, reset think time
				if ( pEntity->IsEFlagSet(EFL_NO_GAME_PHYSICS_SIMULATION) )
				{
					m_simThinkList[m_entinfoIndex[index]].nextThinkTick = pEntity->GetFirstThinkTick();
					contract_assert( m_simThinkList[m_entinfoIndex[index]].nextThinkTick>=0 );
				}
				else
				{
					m_simThinkList[m_entinfoIndex[index]].nextThinkTick = 0;
				}
			}
		}
	}

private:
	unsigned short m_entinfoIndex[NUM_ENT_ENTRIES];
	std::vector< simthinkentry_t >	m_simThinkList;
};

class CPostClientMessageManager
{
public:
	~CPostClientMessageManager();
private:
public:
	void LevelShutdownPostEntity()
	{
		m_list.clear(); m_list.shrink_to_fit();
	}
	void AddEntity( CBaseEntity *pEntity )
	{
		m_list.push_back( (unsigned short)pEntity->GetRefEHandle().GetEntryIndex() );
	}
	void PostClientMessagesSent()
	{
		for ( int i = std::ssize( m_list )-1; i >= 0; --i )
		{
			CBaseEntity *pEntity = (CBaseEntity *)gEntList.GetEntInfoPtrByIndex( m_list[i] )->m_pEntity;

			if ( pEntity )
			{
				pEntity->PostClientMessagesSent();
			}
		}
		m_list.clear();
	}
private:
	// UNDONE: Need to use ehandles instead?
	std::vector< unsigned short >	m_list;
};

class CEntityTouchManager
{
public:
	~CEntityTouchManager();
private:
public:
	// called by CEntityListSystem
	void LevelInitPreEntity() 
	{ 
		gEntList.AddListenerEntity( this );
		Clear(); 
	}
	void LevelShutdownPostEntity() 
	{ 
		gEntList.RemoveListenerEntity( this );
		Clear(); 
	}
	void FrameUpdatePostEntityThink();

	void Clear()
	{
		m_updateList.clear(); m_updateList.shrink_to_fit();
	}
	
	// entity listener (gEntList.AddListenerEntity)
	void OnEntityCreated( CBaseEntity *pEntity ) {}
	void OnEntityDeleted( CBaseEntity *pEntity )
	{
		if ( !pEntity->GetCheckUntouch() )
			return;
		int index = ks::find_index( m_updateList, pEntity );
		if ( ks::is_valid_index( m_updateList, index ) )
		{
			ks::swap_remove( m_updateList, index );
		}
	}
	void AddEntity( CBaseEntity *pEntity )
	{
		if ( pEntity->IsMarkedForDeletion() )
			return;

		contract_assert( !ks::is_valid_index( m_updateList, ks::find_index( m_updateList, pEntity ) ) );
		m_updateList.push_back( pEntity );
	}

	void RemoveEntity( CBaseEntity *pEntity )
	{
		ks::swap_erase_first( m_updateList, pEntity );
	}

private:
	std::vector< CBaseEntity * >	m_updateList;
};


class CRotDoor : public CBaseDoor
{
	[[no_unique_address]] ks::kind_stamp< CRotDoor > m_kindStamp{ this };
public:
	~CRotDoor();
private:
public:
	DECLARE_CLASS( CRotDoor, CBaseDoor );

	void Spawn_Impl( void );
	bool CreateVPhysics_Impl();
	// This is ONLY used by the node graph to test movement through a door
	void SetToggleState_Impl( int state );
	bool IsRotatingDoor_Impl() { return true; }

	[[= ks::reflect::Key{ .name = "solidbsp" } ]] bool m_bSolidBsp;

	DECLARE_DATADESC();
};

class CDynamicLight : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CDynamicLight > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CDynamicLight();
private:
public:
	~CDynamicLight();
private:
	[[= ks::reflect::NetTable{ .name = "DT_DynamicLight" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CDynamicLight, CBaseEntity );

	void Spawn_Impl( void );
	void DynamicLightThink( void );
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );

	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	// Turn on and off the light
	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void InputTurnOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void InputTurnOff( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );

public:
	unsigned char m_ActualFlags;
	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED } ]] ks::net::var< unsigned char > m_Flags{ this };
	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "style", .input = true } ]] ks::net::var< unsigned char > m_LightStyle{ this };
	bool	m_On;
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "distance", .input = true } ]] ks::net::var< float > m_Radius{ this };
	[[= ks::reflect::Net{ .bits = NUM_DL_EXPONENT_BITS } ]] [[= ks::reflect::Key{ .name = "brightness", .input = true } ]] ks::net::var< int > m_Exponent{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = 0.0, .high = 360.0f } ]] [[= ks::reflect::Key{ .name = "_inner_cone", .input = true } ]] ks::net::var< float > m_InnerAngle{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = 0.0, .high = 360.0f } ]] [[= ks::reflect::Key{ .name = "_cone", .input = true } ]] ks::net::var< float > m_OuterAngle{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "spotlight_radius", .input = true } ]] ks::net::var< float > m_SpotRadius{ this };
};

class CBubbling : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CBubbling > m_kindStamp{ this };
public:
	~CBubbling();
private:
	[[= ks::reflect::KeyFrom<"m_flSpeed", ks::reflect::Key{ .name = "current" } >{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CBubbling, CBaseEntity );

	void	Spawn_Impl( void );
	void	Precache_Impl( void );

	void	FizzThink( void );

	// Input handlers.
	[[= ks::reflect::Input{ .name = "Activate", .type = FIELD_VOID } ]] void	InputActivate( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Deactivate", .type = FIELD_VOID } ]] void	InputDeactivate( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void	InputToggle( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "SetCurrent", .type = FIELD_INTEGER } ]] void	InputSetCurrent( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetDensity", .type = FIELD_INTEGER } ]] void	InputSetDensity( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetFrequency", .type = FIELD_INTEGER } ]] void	InputSetFrequency( inputdata_t &inputdata );

	DECLARE_DATADESC();

private:

	void TurnOn();
	void TurnOff();
	void Toggle();

	[[= ks::reflect::Key{ .name = "density" } ]] int		m_density;
	[[= ks::reflect::Key{ .name = "frequency" } ]] int		m_frequency;
	int		m_bubbleModel;
	int		m_state;
};

class CEnvTracer : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvTracer > m_kindStamp{ this };
public:
	~CEnvTracer();
private:
public:
	DECLARE_CLASS( CEnvTracer, CPointEntity );

	void Spawn_Impl( void );
	void TracerThink( void );
	void Activate_Impl( void );

	DECLARE_DATADESC();

	Vector m_vecEnd;
	[[= ks::reflect::Key{ .name = "delay" } ]] float  m_flDelay;
};

class CGibShooter : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CGibShooter > m_kindStamp{ this };
public:
	~CGibShooter();
private:
public:
	DECLARE_CLASS( CGibShooter, CBaseEntity );

	void Spawn_Impl( void );
	void Precache_Impl( void );
	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	CGib * CreateGib( void );
	CGib * CreateGib_Impl( void );

protected:
	// Purpose:
	CBaseEntity *SpawnGib( const Vector &vecShootDir, float flSpeed );

	DECLARE_DATADESC();
private:
	void InitPointGib( CGib *pGib, const Vector &vecShootDir, float flSpeed );
	void ShootThink( void );

protected:
	[[= ks::reflect::Key{ .name = "m_iGibs" } ]] int		m_iGibs;
	int		m_iGibCapacity;
	int		m_iGibMaterial;
	int		m_iGibModelIndex;
	[[= ks::reflect::Key{ .name = "m_flVelocity" } ]] float	m_flGibVelocity;
	[[= ks::reflect::Key{ .name = "gibangles" } ]] QAngle	m_angGibRotation;
	[[= ks::reflect::Key{ .name = "gibanglevelocity" } ]] float	m_flGibAngVelocity;
	[[= ks::reflect::Key{ .name = "m_flVariance" } ]] float	m_flVariance;
	[[= ks::reflect::Key{ .name = "m_flGibLife" } ]] float	m_flGibLife;
	[[= ks::reflect::Key{ .name = "Simulation" } ]] int		m_nSimulationType;
	int		m_nMaxGibModelFrame;
	[[= ks::reflect::Key{ .name = "delay" } ]] float	m_flDelay;

	[[= ks::reflect::Key{ .name = "nogibshadows" } ]] bool	m_bNoGibShadows;

	bool	m_bIsSprite;
	[[= ks::reflect::Key{ .name = "LightingOrigin" } ]] string_t m_iszLightingOrigin;

	// ----------------
	//	Inputs
	// ----------------
	[[= ks::reflect::Input{ .name = "Shoot", .type = FIELD_VOID } ]] void InputShoot( inputdata_t &inputdata );
};

class CEnvShooter : public CGibShooter
{
	[[no_unique_address]] ks::kind_stamp< CEnvShooter > m_kindStamp{ this };
public:
	~CEnvShooter();
private:
public:
	DECLARE_CLASS( CEnvShooter, CGibShooter );

	CEnvShooter() { m_flGibGravityScale = 1.0f; }
	void		Precache_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool		KeyValue_Impl( const char *szKeyName, const char *szValue );

	CGib		*CreateGib_Impl( void );

	DECLARE_DATADESC();

public:

	[[= ks::reflect::Key{ .name = "skin" } ]] int m_nSkin;
	[[= ks::reflect::Key{ .name = "scale" } ]] float m_flGibScale;
	[[= ks::reflect::Key{ .name = "gibgravityscale" } ]] float m_flGibGravityScale;

};

class CRotorWashShooter : public CEnvShooter, public IRotorWashShooter
{
	[[no_unique_address]] ks::kind_stamp< CRotorWashShooter > m_kindStamp{ this };
public:
	~CRotorWashShooter();
private:
public:
	DECLARE_CLASS( CRotorWashShooter, CEnvShooter );
	DECLARE_DATADESC();

	void Spawn_Impl();

public:
	// Inherited from IRotorWashShooter
	CBaseEntity * DoWashPush_Impl( float flTimeSincePushStarted, const Vector &vecForce );

private:
	// Amount of time we need to spend under the rotor before we shoot
	[[= ks::reflect::Key{ .name = "rotortime" } ]] float m_flTimeUnderRotor;
	[[= ks::reflect::Key{ .name = "rotortimevariance" } ]] float m_flTimeUnderRotorVariance;

	// Last time we were hit with a wash...
	float m_flLastWashStartTime;
	float m_flNextGibTime;
};

class CTestEffect : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CTestEffect > m_kindStamp{ this };
public:
	~CTestEffect();
private:
public:
	DECLARE_CLASS( CTestEffect, CBaseEntity );

	void	Spawn_Impl( void );
	void	Precache_Impl( void );
	// bool	KeyValue( const char *szKeyName, const char *szValue );
	void Think_Impl( void );
	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	int		m_iLoop;
	int		m_iBeam;
	CBeam	*m_pBeam[24];
	float	m_flBeamTime[24];
	float	m_flStartTime;
};

class CBlood : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CBlood > m_kindStamp{ this };
public:
	~CBlood();
private:
public:
	DECLARE_CLASS( CBlood, CPointEntity );

	void	Precache_Impl();
	void	Spawn_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool	KeyValue_Impl( const char *szKeyName, const char *szValue );

	inline	int		Color( void ) { return m_Color; }
	inline	float 	BloodAmount( void ) { return m_flAmount; }

	inline	void SetColor( int color ) { m_Color = color; }

	// Input handlers
	[[= ks::reflect::Input{ .name = "EmitBlood", .type = FIELD_VOID } ]] void InputEmitBlood( inputdata_t &inputdata );

	Vector	Direction( void );
	Vector	BloodPosition( CBaseEntity *pActivator );

	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "spraydir" } ]] Vector m_vecSprayDir;
	[[= ks::reflect::Key{ .name = "amount" } ]] float m_flAmount;
	int m_Color;

private:
};

class CEnvFunnel : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvFunnel > m_kindStamp{ this };
public:
	~CEnvFunnel();
private:
public:
	DECLARE_CLASS( CEnvFunnel, CBaseEntity );

	void	Spawn_Impl( void );
	void	Precache_Impl( void );
	void	Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	int		m_iSprite;	// Don't save, precache
};

class CEnvBeverage : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvBeverage > m_kindStamp{ this };
public:
	~CEnvBeverage();
private:
public:
	DECLARE_CLASS( CEnvBeverage, CBaseEntity );

	void	Spawn_Impl( void );
	void	Precache_Impl( void );
	void	Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	using BaseClass::KeyValue_Impl;
	bool	KeyValue_Impl( const char *szKeyName, const char *szValue );

	// Input handlers.
	[[= ks::reflect::Input{ .name = "Activate", .type = FIELD_VOID } ]] void	InputActivate( inputdata_t &inputdata );

	DECLARE_DATADESC();

public:
	bool	m_CanInDispenser;
	int		m_nBeverageType;
};

class CItemSoda : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CItemSoda > m_kindStamp{ this };
public:
	~CItemSoda();
private:
public:
	DECLARE_CLASS( CItemSoda, CBaseAnimating );

	void	Spawn_Impl( void );
	void	Precache_Impl( void );
	void	CanThink ( void );
	void	CanTouch ( CBaseEntity *pOther );

};

class CPrecipitation : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CPrecipitation > m_kindStamp{ this };
public:
	~CPrecipitation();
private:
	[[= ks::reflect::NetTable{ .name = "DT_Precipitation" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CPrecipitation, CBaseEntity );
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	CPrecipitation();
	int UpdateTransmitState_Impl();
	void	Spawn_Impl( void );

	// bits: Q_log2( NUM_PRECIPITATION_TYPES ) + 1, spelled out because Q_log2 is a runtime call.
	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "preciptype" } ]] ks::net::var< PrecipitationType_t > m_nPrecipType{ this };
};

class CPrecipitationBlocker : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CPrecipitationBlocker > m_kindStamp{ this };
public:
	~CPrecipitationBlocker();
private:
	[[= ks::reflect::NetTable{ .name = "DT_PrecipitationBlocker" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CPrecipitationBlocker, CBaseEntity );
	DECLARE_SERVERCLASS();

	CPrecipitationBlocker();
	void	Spawn_Impl( void );
	int		UpdateTransmitState_Impl( void );
};

class CDetailBlocker : public CServerOnlyEntity
{
	[[no_unique_address]] ks::kind_stamp< CDetailBlocker > m_kindStamp{ this };
	DECLARE_CLASS( CDetailBlocker, CServerOnlyEntity );
public:

	CDetailBlocker() : CServerOnlyEntity() {}
	~CDetailBlocker() {}
};

class CEnvWind : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvWind > m_kindStamp{ this };
public:
	~CEnvWind();
private:
	[[= ks::reflect::NetTable{ .name = "DT_EnvWind", .base = false } ]]
	[[= ks::reflect::KeyFrom<"m_EnvWindShared.m_iMinWind", ks::reflect::Key{ .name = "minwind" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_EnvWindShared.m_iMaxWind", ks::reflect::Key{ .name = "maxwind" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_EnvWindShared.m_iMinGust", ks::reflect::Key{ .name = "mingust" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_EnvWindShared.m_iMaxGust", ks::reflect::Key{ .name = "maxgust" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_EnvWindShared.m_flMinGustDelay", ks::reflect::Key{ .name = "mingustdelay" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_EnvWindShared.m_flMaxGustDelay", ks::reflect::Key{ .name = "maxgustdelay" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_EnvWindShared.m_iGustDirChange", ks::reflect::Key{ .name = "gustdirchange" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_EnvWindShared.m_flGustDuration", ks::reflect::Key{ .name = "gustduration" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_EnvWindShared.m_OnGustStart", ks::reflect::Key{ .name = "OnGustStart" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_EnvWindShared.m_OnGustEnd", ks::reflect::Key{ .name = "OnGustEnd" } >{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CEnvWind, CBaseEntity );

	void	Spawn_Impl( void );
	void	Precache_Impl( void );
	void	WindThink( void );
	int		UpdateTransmitState_Impl( void );

	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

private:
	[[= ks::reflect::Net{} ]] CEnvWindShared m_EnvWindShared; // FIXME - fails to compile as networked var due to operator= problem
};

class CEmbers : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEmbers > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CEmbers();
private:
public:
	~CEmbers();
private:
	[[= ks::reflect::NetTable{ .name = "DT_Embers" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CEmbers, CBaseEntity );

	void	Spawn_Impl( void );
	void	Precache_Impl( void );

	void	EmberUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "density" } ]] ks::net::var< int > m_nDensity{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "lifetime" } ]] ks::net::var< int > m_nLifetime{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "speed" } ]] ks::net::var< int > m_nSpeed{ this };

	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bEmit{ this };

	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();
};

class CPhysicsWire : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CPhysicsWire > m_kindStamp{ this };
public:
	~CPhysicsWire();
private:
public:
	DECLARE_CLASS( CPhysicsWire, CBaseEntity );

	void	Spawn_Impl( void );
	void	Precache_Impl( void );

	DECLARE_DATADESC();

protected:

	bool SetupPhysics( void );

	[[= ks::reflect::Key{ .name = "Density" } ]] int		m_nDensity;
};

class CEnvMuzzleFlash : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvMuzzleFlash > m_kindStamp{ this };
public:
	~CEnvMuzzleFlash();
private:
	DECLARE_CLASS( CEnvMuzzleFlash, CPointEntity );

public:
	void Spawn_Impl();

	// Input handlers
	[[= ks::reflect::Input{ .name = "Fire", .type = FIELD_VOID } ]] void	InputFire( inputdata_t &inputdata );

	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "scale" } ]] float	m_flScale;
	[[= ks::reflect::Key{ .name = "parentattachment" } ]] string_t m_iszParentAttachment;
};

class CEnvSplash : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvSplash > m_kindStamp{ this };
public:
	~CEnvSplash();
private:
	DECLARE_CLASS( CEnvSplash, CPointEntity );

public:
	void Precache_Impl();
	void Spawn_Impl();

	// Input handlers
	[[= ks::reflect::Input{ .name = "Splash", .type = FIELD_VOID } ]] void	InputSplash( inputdata_t &inputdata );

protected:

	[[= ks::reflect::Key{ .name = "scale" } ]] float	m_flScale;

	DECLARE_DATADESC();
};

class CEnvGunfire : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvGunfire > m_kindStamp{ this };
public:
	~CEnvGunfire();
private:
public:
	DECLARE_CLASS( CEnvGunfire, CPointEntity );

	CEnvGunfire()
	{
		// !!!HACKHACK
		// These fields came along kind of late, so they get
		// initialized in the constructor for now. (sjb)
		m_flBias = 1.0f;
		m_bCollide = false;
	}

	void Precache_Impl();
	void Spawn_Impl();
	void Activate_Impl();
	void StartShooting();
	void StopShooting();
	void ShootThink();
	void UpdateTarget();
	void FireBullet(
		Vector vecSrc,	// shooting postion
		const QAngle &shootAngles,  //shooting angle
		float flDistance, // max distance 
		float flPenetration, // the power of the penetration
		int nPenetrationCount,
		int iBulletType, // ammo type
		int iDamage, // base damage
		float flRangeModifier, // damage range modifier
		CBaseEntity *pevAttacker, // shooter
		bool bDoEffects,
		float xSpread, float ySpread,
		const char *pszTracerName
		);

	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );

	[[= ks::reflect::Key{ .name = "minburstsize" } ]] int	m_iMinBurstSize;
	[[= ks::reflect::Key{ .name = "maxburstsize" } ]] int m_iMaxBurstSize;

	[[= ks::reflect::As{ FIELD_TIME } ]] [[= ks::reflect::Key{ .name = "minburstdelay" } ]] float m_flMinBurstDelay;
	[[= ks::reflect::As{ FIELD_TIME } ]] [[= ks::reflect::Key{ .name = "maxburstdelay" } ]] float m_flMaxBurstDelay;

	[[= ks::reflect::Key{ .name = "rateoffire" } ]] float m_flRateOfFire;

	[[= ks::reflect::Key{ .name = "shootsound" } ]] string_t	m_iszShootSound;
	[[= ks::reflect::Key{ .name = "tracertype" } ]] string_t	m_iszTracerType;
	[[= ks::reflect::Key{ .name = "weaponname" } ]] string_t	m_iszWeaponName;

	[[= ks::reflect::Key{ .name = "startdisabled" } ]] bool m_bDisabled;

	int	m_iShotsRemaining;

	[[= ks::reflect::Key{ .name = "spread" } ]] int		m_iSpread;
	Vector	m_vecSpread;
	Vector	m_vecTargetPosition;
	float	m_flTargetDist;

	[[= ks::reflect::Key{ .name = "bias" } ]] float	m_flBias;
	[[= ks::reflect::Key{ .name = "collisions" } ]] bool	m_bCollide;

	EHANDLE m_hTarget;

	DECLARE_DATADESC();
};

class CEnvViewPunch : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvViewPunch > m_kindStamp{ this };
public:
	~CEnvViewPunch();
private:
public:

	DECLARE_CLASS( CEnvViewPunch, CPointEntity );

	void Spawn_Impl();

	// Input handlers
	[[= ks::reflect::Input{ .name = "ViewPunch", .type = FIELD_VOID } ]] void InputViewPunch( inputdata_t &inputdata );

private:

	[[= ks::reflect::Key{ .name = "radius" } ]] float m_flRadius;
	[[= ks::reflect::Key{ .name = "punchangle" } ]] QAngle m_angViewPunch;

	void DoViewPunch();

	DECLARE_DATADESC();
};

class CEnvEntityIgniter : public CBaseEntity 
{
	[[no_unique_address]] ks::kind_stamp< CEnvEntityIgniter > m_kindStamp{ this };
public:
	~CEnvEntityIgniter();
private:
public:
	DECLARE_CLASS( CEnvEntityIgniter, CBaseEntity );
	DECLARE_DATADESC();

	void Precache_Impl();

protected:
	[[= ks::reflect::Input{ .name = "Ignite", .type = FIELD_VOID } ]] void InputIgnite( inputdata_t &inputdata );
	[[= ks::reflect::Key{ .name = "lifetime" } ]] float m_flLifetime;
};

class CEntityListSystem : public CAutoGameSystemPerFrame
{
public:
	~CEntityListSystem();
private:
public:
	CEntityListSystem( char const *name );
	void LevelInitPreEntity_Impl()
	{
		g_NotifyList.LevelInitPreEntity();
		g_TouchManager.LevelInitPreEntity();
		g_AimManager.LevelInitPreEntity();
		g_SimThinkManager.LevelInitPreEntity();
	}
	void LevelShutdownPreEntity_Impl()
	{
		g_NotifyList.LevelShutdownPreEntity();
	}
	void LevelShutdownPostEntity_Impl()
	{
		g_TouchManager.LevelShutdownPostEntity();
		g_AimManager.LevelShutdownPostEntity();
		g_PostClientManager.LevelShutdownPostEntity();
		g_SimThinkManager.LevelShutdownPostEntity();
		CBaseEntityClassList *pClassList = s_pClassLists;
		while ( pClassList )
		{
			pClassList->LevelShutdownPostEntity();
			pClassList = pClassList->m_pNextClassList;
		}
	}

	void FrameUpdatePostEntityThink_Impl()
	{
		g_TouchManager.FrameUpdatePostEntityThink();

		if ( m_bRespawnAllEntities )
		{
			m_bRespawnAllEntities = false;

			// Don't change globalstate owing to deletion here
			GlobalEntity_EnableStateUpdates( false );

			// Remove all entities
			int nPlayerIndex = -1;
			CBaseEntity *pEnt = gEntList.FirstEnt();
			while ( pEnt )
			{
				CBaseEntity *pNextEnt = gEntList.NextEnt( pEnt );
				if ( pEnt->IsPlayer() )
				{
					nPlayerIndex = pEnt->entindex();
				}
				if ( !pEnt->IsEFlagSet( EFL_KEEP_ON_RECREATE_ENTITIES ) )
				{
					UTIL_Remove( pEnt );
				}
				pEnt = pNextEnt;
			}
			
			gEntList.CleanupDeleteList();

			GlobalEntity_EnableStateUpdates( true );

			// Allows us to immediately re-use the edict indices we just freed to avoid edict overflow
			engine->AllowImmediateEdictReuse();

			CRespawnEntitiesFilter filter;
			MapEntity_ParseAllEntities( engine->GetMapEntitiesString(), &filter, true );

			// Allocate a CBasePlayer for pev, and call spawn
			if ( nPlayerIndex >= 0 )
			{
				edict_t *pEdict = INDEXENT( nPlayerIndex );
				ClientPutInServer( pEdict, "unnamed" );
				ClientActive( pEdict, false );

				CBasePlayer *pPlayer = ( CBasePlayer * )CBaseEntity::Instance( pEdict );
				SceneManager_ClientActive( pPlayer );
			}
		}
	}

	bool m_bRespawnAllEntities;
};





