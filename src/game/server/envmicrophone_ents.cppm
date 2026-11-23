// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2007 Valve Corporation

module;
#include "eiface.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "util.h"
#include "igameevents.h"
#include "stringregistry.h"
#include "eventlist.h"
#include "declare_class.h"
#include "collisionutils.h"
#include "server_class.h"
#include "reflect_sendtable.h"
#include "reflect_annotations.h"
module ks.server:envmicrophone_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.math.compressed_vector;
import ks.math.ssemath;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.vprof;
import ks.core.threadtools;
import ks.game.tempentity;
import ks.math.mathlib;
import ks.tier1.createinterface;
import ks.tier1.registry;
import ks.core.random;
import ks.tier1.iconvar;
import ks.game.triggers_shared;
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

inline constexpr auto MAX_FILTERS = 10;

enum filter_t
{
	FILTER_AND,
	FILTER_OR,
};

// The entity classes of envmicrophone.cpp (their members are defined there), visible to :entity_kinds.

class CShower : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CShower > m_kindStamp{ this };
public:
	~CShower();
private:
public:
	DECLARE_CLASS( CShower, CPointEntity );

	void Spawn_Impl( void );
	void Think_Impl( void );
	void Touch_Impl( CBaseEntity *pOther );
	int ObjectCaps_Impl( void ) { return FCAP_DONT_SAVE; }
};

class CEnvExplosion : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvExplosion > m_kindStamp{ this };
public:
	~CEnvExplosion();
private:
public:
	DECLARE_CLASS( CEnvExplosion, CPointEntity );

	CEnvExplosion( void )
	{
		// Default to invalid.
		m_sFireballSprite = -1;
	};

	void Precache_Impl( void );
	void Spawn_Impl( );
	void Smoke ( void );
	void SetCustomDamageType( int iType ) { m_iCustomDamageType = iType; }
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );

	int DrawDebugTextOverlays_Impl(void);

	// Input handlers
	[[= ks::reflect::Input{ .name = "Explode", .type = FIELD_VOID } ]] void InputExplode( inputdata_t &inputdata );

	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "iMagnitude" } ]] int m_iMagnitude;// how large is the fireball? how much damage?
	[[= ks::reflect::Key{ .name = "iRadiusOverride" } ]] int m_iRadiusOverride;// For use when m_iMagnitude results in larger radius than designer desires.
	int m_spriteScale; // what's the exact fireball sprite scale? 
	[[= ks::reflect::Key{ .name = "DamageForce" } ]] float m_flDamageForce;	// How much damage force should we use?
	string_t m_iszFireballSprite;
	short m_sFireballSprite;
	EHANDLE m_hInflictor;
	int m_iCustomDamageType;

	// passed along to the RadiusDamage call
	[[= ks::reflect::Key{ .name = "ignoredClass" } ]] int m_iClassIgnore;
	[[= ks::reflect::Key{ .name = "ignoredEntity" } ]] EHANDLE m_hEntityIgnore;

};

class CFilterMultiple : public CBaseFilter
{
	[[no_unique_address]] ks::kind_stamp< CFilterMultiple > m_kindStamp{ this };
public:
	~CFilterMultiple();
private:
	DECLARE_CLASS( CFilterMultiple, CBaseFilter );
	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "FilterType" } ]] filter_t	m_nFilterType;
	[[= ks::reflect::Key{ .name = "Filter10", .index = 9 } ]] [[= ks::reflect::Key{ .name = "Filter09", .index = 8 } ]] [[= ks::reflect::Key{ .name = "Filter08", .index = 7 } ]] [[= ks::reflect::Key{ .name = "Filter07", .index = 6 } ]] [[= ks::reflect::Key{ .name = "Filter06", .index = 5 } ]] [[= ks::reflect::Key{ .name = "Filter05", .index = 4 } ]] [[= ks::reflect::Key{ .name = "Filter04", .index = 3 } ]] [[= ks::reflect::Key{ .name = "Filter03", .index = 2 } ]] [[= ks::reflect::Key{ .name = "Filter02", .index = 1 } ]] [[= ks::reflect::Key{ .name = "Filter01", .index = 0 } ]] string_t	m_iFilterName[MAX_FILTERS];
	EHANDLE		m_hFilter[MAX_FILTERS];public:
	

	bool PassesFilterImpl_Impl( CBaseEntity *pCaller, CBaseEntity *pEntity );
private:public:
	
	bool PassesDamageFilterImpl_Impl(const CTakeDamageInfo &info);
private:
	public: void Activate_Impl(void);
	private:
};

class CFilterName : public CBaseFilter
{
	[[no_unique_address]] ks::kind_stamp< CFilterName > m_kindStamp{ this };
public:
	~CFilterName();
private:
	DECLARE_CLASS( CFilterName, CBaseFilter );
	DECLARE_DATADESC();

public:
	[[= ks::reflect::Key{ .name = "filtername" } ]] string_t m_iFilterName;

	bool PassesFilterImpl_Impl( CBaseEntity *pCaller, CBaseEntity *pEntity )
	{
		// special check for !player as GetEntityName for player won't return "!player" as a name
		if (FStrEq(STRING(m_iFilterName), "!player"))
		{
			return pEntity->IsPlayer();
		}
		else
		{
			return pEntity->NameMatches( STRING(m_iFilterName) );
		}
	}
};

class CFilterModel : public CBaseFilter
{
	[[no_unique_address]] ks::kind_stamp< CFilterModel > m_kindStamp{ this };
public:
	~CFilterModel();
private:
	DECLARE_CLASS( CFilterModel, CBaseFilter );
	DECLARE_DATADESC();

public:
	[[= ks::reflect::Key{ .name = "model" } ]] string_t m_iFilterModel;

	bool PassesFilterImpl_Impl( CBaseEntity *pCaller, CBaseEntity *pEntity )
	{
		return ( FStrEq( STRING( m_iFilterModel ), STRING( pEntity->GetModelName() ) ) );

	}
};

class CFilterContext : public CBaseFilter
{
	[[no_unique_address]] ks::kind_stamp< CFilterContext > m_kindStamp{ this };
public:
	~CFilterContext();
private:
	DECLARE_CLASS( CFilterContext, CBaseFilter );
	DECLARE_DATADESC();

public:
	[[= ks::reflect::Key{ .name = "ResponseContext" } ]] string_t m_iFilterContext;

	bool PassesFilterImpl_Impl( CBaseEntity *pCaller, CBaseEntity *pEntity )
	{
		int i = pEntity->FindContextByName( STRING( m_iFilterContext ) );
		return ( ( i != -1 && std::atoi( pEntity->GetContextValue( i ) ) > 0 ) );
	}
};

class CFilterClass : public CBaseFilter
{
	[[no_unique_address]] ks::kind_stamp< CFilterClass > m_kindStamp{ this };
public:
	~CFilterClass();
private:
	DECLARE_CLASS( CFilterClass, CBaseFilter );
	DECLARE_DATADESC();

public:
	[[= ks::reflect::Key{ .name = "filterclass" } ]] string_t m_iFilterClass;

	bool PassesFilterImpl_Impl( CBaseEntity *pCaller, CBaseEntity *pEntity )
	{
		return pEntity->ClassMatches( STRING(m_iFilterClass) );
	}
};

class FilterTeam : public CBaseFilter
{
	[[no_unique_address]] ks::kind_stamp< FilterTeam > m_kindStamp{ this };
public:
	~FilterTeam();
private:
	DECLARE_CLASS( FilterTeam, CBaseFilter );
	DECLARE_DATADESC();

public:
	[[= ks::reflect::Key{ .name = "filterteam" } ]] int		m_iFilterTeam;

	bool PassesFilterImpl_Impl( CBaseEntity *pCaller, CBaseEntity *pEntity )
	{
	 	return ( pEntity != nullptr && pEntity->GetTeamNumber() == m_iFilterTeam );
	}
};

class CFilterMassGreater : public CBaseFilter
{
	[[no_unique_address]] ks::kind_stamp< CFilterMassGreater > m_kindStamp{ this };
public:
	~CFilterMassGreater();
private:
	DECLARE_CLASS( CFilterMassGreater, CBaseFilter );
	DECLARE_DATADESC();

public:
	[[= ks::reflect::Key{ .name = "filtermass" } ]] float m_fFilterMass;

	bool PassesFilterImpl_Impl( CBaseEntity *pCaller, CBaseEntity *pEntity )
	{
		if ( pEntity->VPhysicsGetObject() == nullptr )
			return false;

		return ( pEntity->VPhysicsGetObject()->GetMass() > m_fFilterMass );
	}
};

class FilterDamageType : public CBaseFilter
{
	[[no_unique_address]] ks::kind_stamp< FilterDamageType > m_kindStamp{ this };
public:
	~FilterDamageType();
private:
	DECLARE_CLASS( FilterDamageType, CBaseFilter );
	DECLARE_DATADESC();

protected:public:
	

	bool PassesFilterImpl_Impl(CBaseEntity *pCaller, CBaseEntity *pEntity )
	{
		ASSERT( false );
	 	return true;
	}
protected:public:
	

	bool PassesDamageFilterImpl_Impl(const CTakeDamageInfo &info)
	{
	 	return (info.GetDamageType() & ~DMG_DIRECT) == m_iDamageType;
	}
protected:

	[[= ks::reflect::Key{ .name = "damagetype" } ]] int m_iDamageType;
};

class CFilterEnemy : public CBaseFilter
{
	[[no_unique_address]] ks::kind_stamp< CFilterEnemy > m_kindStamp{ this };
public:
	~CFilterEnemy();
private:
	DECLARE_CLASS( CFilterEnemy, CBaseFilter );
		// NOT SAVED	
		// m_iszPlayerName
	DECLARE_DATADESC();

public:

	bool PassesFilterImpl_Impl( CBaseEntity *pCaller, CBaseEntity *pEntity );
	bool PassesDamageFilterImpl_Impl( const CTakeDamageInfo &info );

private:

	bool	PassesNameFilter( CBaseEntity *pCaller );
	bool	PassesProximityFilter( CBaseEntity *pCaller, CBaseEntity *pEnemy );
	bool	PassesMobbedFilter( CBaseEntity *pCaller, CBaseEntity *pEnemy );

	[[= ks::reflect::Key{ .name = "filtername" } ]] string_t	m_iszEnemyName;				// Name or classname
	[[= ks::reflect::Key{ .name = "filter_radius" } ]] float		m_flRadius;					// Radius (enemies are acquired at this range)
	[[= ks::reflect::Key{ .name = "filter_outer_radius" } ]] float		m_flOuterRadius;			// Outer radius (enemies are LOST at this range)
	[[= ks::reflect::Key{ .name = "filter_max_per_enemy" } ]] int			m_nMaxSquadmatesPerEnemy;	// Maximum number of squadmates who may share the same enemy
	string_t	m_iszPlayerName;			// "!player"

};

class CFire : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFire > m_kindStamp{ this };
public:
	~CFire();
private:
public:
	DECLARE_CLASS( CFire, CBaseEntity );
	
	int DrawDebugTextOverlays_Impl(void);

	CFire( void );
	
	void UpdateOnRemove_Impl( void );

	void	Precache_Impl( void );
	void	Init( const Vector &position, float scale, float attackTime, float fuel, int flags, int fireType );
	bool	GoOut();
	
	void	BurnThink();
	void	GoOutThink();
	void	GoOutInSeconds( float seconds );

	void	SetOwner( CBaseEntity *hOwner ) { m_hOwner = hOwner; }
	
	void	Scale( float end, float time );
	void	AddHeat( float heat, bool selfHeat = false );
	int		OnTakeDamage_Impl( const CTakeDamageInfo &info );

	bool	IsBurning( void ) const;

	bool	GetFireDimensions( Vector *pFireMins, Vector *pFireMaxs );
	
	void	Extinguish( float heat );
	void	DestroyEffect();

	void Update( float simTime );

	void	Spawn_Impl( void );
	void	Activate_Impl( void );
	void	StartFire( void );
	void	Start();
	void	SetToOutSize()
	{
		UTIL_SetSize( this, Vector(-8,-8,0), Vector(8,8,8) );
	}

	float	GetHeatLevel()	{ return m_flHeatLevel; }

	int UpdateTransmitState_Impl();

	void DrawDebugGeometryOverlays_Impl(void) 
	{
		if (m_debugOverlays & OVERLAY_BBOX_BIT) 
		{	
			if ( m_lastDamage > gpGlobals->curtime && m_flHeatAbsorb > 0 )
			{
				NDebugOverlay::EntityBounds(this, 88, 255, 128, 0 ,0);
				char tempstr[512];
				V_snprintf( tempstr, sizeof(tempstr), "Heat: %.1f", m_flHeatAbsorb );
				EntityText(1,tempstr, 0);
			}
			else if ( !IsBurning() )
			{
				NDebugOverlay::EntityBounds(this, 88, 88, 128, 0 ,0);
			}

			if ( IsBurning() )
			{
				Vector mins, maxs;
				if ( GetFireDimensions( &mins, &maxs ) )
				{
					NDebugOverlay::Box(GetAbsOrigin(), mins, maxs, 128, 0, 0, 10, 0);
				}
			}

		}
		BaseClass::DrawDebugGeometryOverlays_Impl();
	}

	void Disable();

	//Inputs
	[[= ks::reflect::Input{ .name = "StartFire", .type = FIELD_VOID } ]] void	InputStartFire( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Extinguish", .type = FIELD_FLOAT } ]] void	InputExtinguish( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ExtinguishTemporary", .type = FIELD_FLOAT } ]] void	InputExtinguishTemporary( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void	InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void	InputDisable( inputdata_t &inputdata );

protected:
	
	void	Spread( void );
	void	SpawnEffect( fireType_e type, float scale );

	CHandle<CBaseFire>	m_hEffect;
	EHANDLE		m_hOwner;
	
	[[= ks::reflect::Key{ .name = "firetype" } ]] int		m_nFireType;

	float	m_flFuel;
	float	m_flDamageTime;
	float	m_lastDamage;
	[[= ks::reflect::Key{ .name = "firesize" } ]] float	m_flFireSize;	// size of the fire in world units
	float	m_flLastNavUpdateTime;	// last time we told the nav mesh about ourselves

	[[= ks::reflect::Key{ .name = "ignitionpoint" } ]] float	m_flHeatLevel;	// Used as a "health" for the fire.  > 0 means the fire is burning
	float	m_flHeatAbsorb;	// This much heat must be "absorbed" before it gets transferred to the flame size
	[[= ks::reflect::Key{ .name = "damagescale" } ]] float	m_flDamageScale;

	float	m_flMaxHeat;
	float	m_flLastHeatLevel;

	//NOTENOTE: Lifetime is an expression of the sum total of these amounts plus the global time when started
	[[= ks::reflect::Key{ .name = "fireattack" } ]] float	m_flAttackTime;	//Amount of time to scale up

	bool	m_bEnabled;
	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool	m_bStartDisabled;
	bool	m_bDidActivate;

	[[= ks::reflect::Key{ .name = "OnIgnited" } ]] COutputEvent	m_OnIgnited;
	[[= ks::reflect::Key{ .name = "OnExtinguished" } ]] COutputEvent	m_OnExtinguished;

	DECLARE_DATADESC();
};

class CEnvFireSource : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvFireSource > m_kindStamp{ this };
public:
	~CEnvFireSource();
private:
	DECLARE_CLASS( CEnvFireSource, CBaseEntity );
public:
	void Spawn_Impl();
	void Think_Impl();
	void TurnOn();
	void TurnOff();
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );

	DECLARE_DATADESC();

private:
	bool		m_bEnabled;
	[[= ks::reflect::Key{ .name = "fireradius" } ]] float		m_radius;
	[[= ks::reflect::Key{ .name = "firedamage" } ]] float		m_damage;
};

class CEnvFireSensor : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvFireSensor > m_kindStamp{ this };
public:
	~CEnvFireSensor();
private:
	DECLARE_CLASS( CEnvFireSensor, CBaseEntity );
public:
	void Spawn_Impl();
	void Think_Impl();
	void TurnOn();
	void TurnOff();
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );

	DECLARE_DATADESC();

private:
	bool			m_bEnabled;
	bool			m_bHeatAtLevel;
	[[= ks::reflect::Key{ .name = "fireradius" } ]] float			m_radius;
	[[= ks::reflect::Key{ .name = "heatlevel" } ]] float			m_targetLevel;
	[[= ks::reflect::Key{ .name = "heattime" } ]] float			m_targetTime;
	float			m_levelTime;

	[[= ks::reflect::Key{ .name = "OnHeatLevelStart" } ]] COutputEvent	m_OnHeatLevelStart;
	[[= ks::reflect::Key{ .name = "OnHeatLevelEnd" } ]] COutputEvent	m_OnHeatLevelEnd;
};

class CFogTrigger : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CFogTrigger > m_kindStamp{ this };
public:
	~CFogTrigger();
private:
	[[= ks::reflect::KeyFrom<"m_fog.colorPrimary", ks::reflect::Key{ .name = "fogcolor" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.colorSecondary", ks::reflect::Key{ .name = "fogcolor2" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.dirPrimary", ks::reflect::Key{ .name = "fogdir" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.enable", ks::reflect::Key{ .name = "fogenable" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.blend", ks::reflect::Key{ .name = "fogblend" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.start", ks::reflect::Key{ .name = "fogstart" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.end", ks::reflect::Key{ .name = "fogend" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.farz", ks::reflect::Key{ .name = "farz" } >{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFogTrigger, CBaseTrigger );
	DECLARE_DATADESC();

	void Spawn_Impl( void );
	void StartTouch_Impl( CBaseEntity *other );
	void EndTouch_Impl( CBaseEntity *other );

	fogparams_t *GetFog( void )
	{
		return &m_fog;
	}

private:
	fogparams_t	m_fog;
};
