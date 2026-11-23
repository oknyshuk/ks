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
module ks.server:breakable;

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
import :animating;
import :core_types;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :game_system;
import :physics;
import :shared_defs;

using namespace ::ks::reflect;

// Entities using COLLISION_GROUP_SPECIAL_PHYSICS should support this interface.
class IMultiplayerPhysics
{
public:
	int GetMultiplayerPhysicsMode(  );
	int		GetMultiplayerPhysicsMode_Impl() = delete;
	float GetMass(  );
	float	GetMass_Impl() = delete;
	bool IsAsleep(  );
	bool	IsAsleep_Impl() = delete;

public:
	// The implementing entity class (the closed set over the entity classes deriving from this,
	// entity_kinds.cppm), set when the entity is made.
	std::uint16_t m_mixinKind = 0;
};

inline constexpr auto PHYSICS_MULTIPLAYER_AUTODETECT = 0; // use multiplayer physics mode as defined in model prop data

inline constexpr auto PHYSICS_MULTIPLAYER_SOLID = 1; // soild, pushes player away

inline constexpr auto PHYSICS_MULTIPLAYER_NON_SOLID = 2; // nonsolid, but pushed by player

inline constexpr auto PHYSICS_MULTIPLAYER_CLIENTSIDE = 3; // Clientside only, nonsolid

//-----------------------------------------------------------------------------
// Purpose: Gamesystem that parses the prop data file
//-----------------------------------------------------------------------------
class CPropData : public CAutoGameSystem
{
public:
	CPropData( void );

	// Inherited from IAutoServerSystem
	void LevelInitPreEntity_Impl( void );
	void LevelShutdownPostEntity_Impl( void );

	// Read in the data from the prop data file
	void ParsePropDataFile( void );

	// Parse a keyvalues section into the prop
	int ParsePropFromKV( CBaseEntity *pProp, IBreakableWithPropData *pBreakableInterface, KeyValues *pSection, KeyValues *pInteractionSection );

	// Fill out a prop's with base data parsed from the propdata file
	int ParsePropFromBase( CBaseEntity *pProp, IBreakableWithPropData *pBreakableInterface, const char *pszPropData );

	// Get a random chunk in the specified breakable section
	const char *GetRandomChunkModel( const char *pszBreakableSection, int iMaxSize = -1 );

protected:
	KeyValues	*m_pKVPropData;
	bool		m_bPropDataLoaded;

	struct propdata_breakablechunk_t
	{
		string_t				iszChunkType;
		std::vector< string_t >	iszChunkModels;
	};
	std::vector< propdata_breakablechunk_t >	m_BreakableChunks;
};

extern CPropData g_PropDataSystem;

struct breakmodel_t
{
	Vector		offset;
	char		modelName[512];
	char		placementName[512];
	float		fadeTime;
	float		fadeMinDist;
	float		fadeMaxDist;
	float		health;
	float		burstScale;
	int			collisionGroup;
	bool		isRagdoll;
	bool		placementIsBone;
	bool		isMotionDisabled;
	mp_break_t	mpBreakMode;
};

struct breakablepropparams_t
{
	breakablepropparams_t( const Vector &_origin, const QAngle &_angles, const Vector &_velocity, const AngularImpulse &_angularVelocity );

	const Vector &origin;
	const QAngle &angles;
	const Vector &velocity;
	const AngularImpulse &angularVelocity;
	float impactEnergyScale;
	float defBurstScale;
	int defCollisionGroup;
};

const char *GetMassEquivalent(float flMass);

int  GetAutoMultiplayerPhysicsMode( Vector size, float mass );

void BreakModelList( std::vector< breakmodel_t > &list, int modelindex, float defBurstScale, int defCollisionGroup );

void PropBreakableCreateAll( int modelindex, IPhysicsObject *pPhysics, const breakablepropparams_t &params, CBaseEntity *pEntity, int iPrecomputedBreakableCount, bool bIgnoreGibLImit, bool defaultLocation = true );

void PropBreakableCreateAll( int modelindex, IPhysicsObject *pPhysics, const Vector &origin, const QAngle &angles, const Vector &velocity, const AngularImpulse &angularVelocity, float impactEnergyScale, float burstScale, int collisionGroup, CBaseEntity *pEntity = nullptr, bool defaultLocation = true );

// Player gibs.
void PrecacheGibsForModel( int iModel );

void BuildGibList( std::vector< breakmodel_t > &list, int modelindex, float defBurstScale, int defCollisionGroup );

CBaseEntity *CreateGibsFromList( std::vector< breakmodel_t > &list, int modelindex, IPhysicsObject *pPhysics, const breakablepropparams_t &params, CBaseEntity *pEntity, int iPrecomputedBreakableCount, bool bIgnoreGibLImit, bool defaultLocation = true, std::vector< EHANDLE > *pGibList = nullptr, bool bBurning = false );





//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CBreakable : public CBaseEntity, public IBreakableWithPropData, public CDefaultPlayerPickupVPhysics
{
	[[no_unique_address]] ks::kind_stamp< CBreakable > m_kindStamp{ this };
public:
	DECLARE_CLASS( CBreakable, CBaseEntity );

	// basic functions
	void Spawn_Impl( void );
	void ParsePropData( void );
	bool CreateVPhysics_Impl( void );
	void Precache_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	void VPhysicsCollision_Impl( int index, gamevcollisionevent_t *pEvent );

	void BreakTouch( CBaseEntity *pOther );
	void DamageSound( void );
	void Break( CBaseEntity *pBreaker );

	// Input handlers
	[[= ks::reflect::Input{ .name = "AddHealth", .type = FIELD_INTEGER } ]] void InputAddHealth( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Break", .type = FIELD_VOID } ]] void InputBreak( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "RemoveHealth", .type = FIELD_INTEGER } ]] void InputRemoveHealth( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetHealth", .type = FIELD_INTEGER } ]] void InputSetHealth( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetMass", .type = FIELD_FLOAT } ]] void InputSetMass( inputdata_t &inputdata );

	// breakables use an overridden takedamage
	int OnTakeDamage_Impl( const CTakeDamageInfo &info );

	// To spark when hit
	void TraceAttack_Impl( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );

	bool IsBreakable( void );
	bool SparkWhenHit( void );

	char const		*DamageDecal_Impl( int bitsDamageType, int gameMaterial );

	void Die( void );
	void			ResetOnGroundFlags(void);

	inline bool		Explodable( void ) { return GetExplosiveRadius() > 0; }

	Materials		GetMaterialType( void ) { return m_Material; }
	static void MaterialSoundRandom( int entindex, Materials soundMaterial, float volume );
	static const char *MaterialSound( Materials precacheMaterial );

	static const char *pSpawnObjects[];

	int DrawDebugTextOverlays_Impl(void);

	DECLARE_DATADESC();

public:
// IBreakableWithPropData
	void			SetDmgModBullet_Impl( float flDmgMod ) { m_flDmgModBullet = flDmgMod; }
	void			SetDmgModClub_Impl( float flDmgMod ) { m_flDmgModClub = flDmgMod; }
	void			SetDmgModExplosive_Impl( float flDmgMod ) { m_flDmgModExplosive = flDmgMod; }
	void			SetDmgModFire( float flDmgMod ) { m_flDmgModFire = flDmgMod; }
	float			GetDmgModBullet_Impl( void ) { return m_flDmgModBullet; }
	float			GetDmgModClub_Impl( void ) { return m_flDmgModClub; }
	float			GetDmgModExplosive_Impl( void ) { return m_flDmgModExplosive; }
	float			GetDmgModFire_Impl( void ) { return m_flDmgModFire; }
	void			SetExplosiveRadius_Impl( float flRadius ) { m_explodeRadius = flRadius; }
	void			SetExplosiveDamage_Impl( float flDamage ) { m_ExplosionMagnitude = flDamage; }
	float			GetExplosiveRadius_Impl( void ) { return m_explodeRadius; }
	float			GetExplosiveDamage_Impl( void ) { return m_ExplosionMagnitude; }
	void			SetPhysicsDamageTable_Impl( string_t iszTableName ) { m_iszPhysicsDamageTableName = iszTableName; }
	string_t		GetPhysicsDamageTable_Impl( void ) { return m_iszPhysicsDamageTableName; }
	void			SetBreakableModel_Impl( string_t iszModel ) { m_iszBreakableModel = iszModel; }
	string_t 		GetBreakableModel_Impl( void ) { return m_iszBreakableModel; }
	void			SetBreakableSkin_Impl( int iSkin ) { m_iBreakableSkin = iSkin; }
	int				GetBreakableSkin_Impl( void ) { return m_iBreakableSkin; }
	void			SetBreakableCount_Impl( int iCount ) { m_iBreakableCount = iCount; }
	int				GetBreakableCount_Impl( void ) { return m_iBreakableCount; }
	void			SetMaxBreakableSize_Impl( int iSize ) { m_iMaxBreakableSize = iSize; }
	int				GetMaxBreakableSize_Impl( void ) { return m_iMaxBreakableSize; }
	void			SetPropDataBlocksLOS_Impl( bool bBlocksLOS ) { SetBlocksLOS( bBlocksLOS ); }
	void			SetPropDataIsAIWalkable_Impl( bool bBlocksLOS ) { SetAIWalkable( bBlocksLOS ); }
	void			SetBasePropData_Impl( string_t iszBase ) { m_iszBasePropData = iszBase; }
	string_t		GetBasePropData_Impl( void ) { return m_iszBasePropData; }
	void			SetInteraction_Impl( propdata_interactions_t Interaction ) { m_iInteractions |= (1 << Interaction); }
	bool			HasInteraction_Impl( propdata_interactions_t Interaction ) { return ( m_iInteractions & (1 << Interaction) ) != 0; }
	void			SetPhysicsMode_Impl(int iMode){}
	int				GetPhysicsMode_Impl() { return PHYSICS_MULTIPLAYER_SOLID; }
	void			SetMultiplayerBreakMode_Impl( mp_break_t mode ) {}
	mp_break_t		GetMultiplayerBreakMode_Impl( void ) const { return MULTIPLAYER_BREAK_DEFAULT; }

protected:
	Materials	m_Material;
	EHANDLE m_hBreaker;			// The entity that broke us. Held as a data member because sometimes breaking is delayed.

private:

	[[= ks::reflect::Key{ .name = "explosion" } ]] Explosions	m_Explosion;
	[[= ks::reflect::Key{ .name = "gibdir" } ]] QAngle		m_GibDir;
	string_t 	m_iszGibModel;
	string_t 	m_iszSpawnObject;
	[[= ks::reflect::Key{ .name = "explodemagnitude" } ]] int			m_ExplosionMagnitude;
	[[= ks::reflect::Key{ .name = "PressureDelay" } ]] float		m_flPressureDelay;		// Delay before breaking when destoyed by pressure
	[[= ks::reflect::Key{ .name = "minhealthdmg" } ]] int			m_iMinHealthDmg;		// minimum damage attacker must have to cause damage
	bool		m_bTookPhysicsDamage;

	string_t	m_iszPropData;
	string_t	m_iszModelName;

protected:

	bool		UpdateHealth( int iNewHealth, CBaseEntity *pActivator );

	[[= ks::reflect::Key{ .name = "physdamagescale", .input = true } ]] float		m_impactEnergyScale;

	[[= ks::reflect::Key{ .name = "OnBreak" } ]] COutputEvent m_OnBreak;
	[[= ks::reflect::Key{ .name = "OnHealthChanged" } ]] COutputFloat m_OnHealthChanged;

	// Prop data storage
	float			m_flDmgModBullet;
	float			m_flDmgModClub;
	float			m_flDmgModExplosive;
	float			m_flDmgModFire;
	string_t		m_iszPhysicsDamageTableName;
	string_t		m_iszBreakableModel;
	int				m_iBreakableSkin;
	int				m_iBreakableCount;
	int				m_iMaxBreakableSize;
	string_t		m_iszBasePropData;	
	int				m_iInteractions;
	[[= ks::reflect::Key{ .name = "PerformanceMode" } ]] PerformanceMode_t m_PerformanceMode;

	float			m_explodeRadius;

public:
	// IPlayerPickupVPhysics
	void OnPhysGunPickup_Impl( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason );
	void OnPhysGunDrop_Impl( CBasePlayer *pPhysGunUser, PhysGunDrop_t Reason );
	CBasePlayer *HasPhysicsAttacker_Impl( float dt );
private:
	CHandle<CBasePlayer>	m_hPhysicsAttacker;
	float					m_flLastPhysicsInfluenceTime;
};



class CBreakable;






inline constexpr auto MAX_NUM_PANELS = 16; //Must match client

//#############################################################################
//  > CWindowPane
//
//  A piece that falls out of the window
//#############################################################################
class CWindowPane : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CWindowPane > m_kindStamp{ this };
public:
	DECLARE_CLASS( CWindowPane, CBaseAnimating );

	static CWindowPane* CreateWindowPane(  const Vector &vecOrigin, const QAngle &vecAngles );

	void			Spawn_Impl( void );
	void			Precache_Impl( void );
	void			PaneTouch( CBaseEntity *pOther );
	void			Die( void );
};

//#############################################################################
//  > CBreakableSurface
//
//  A breakable surface
//#############################################################################
class CBreakableSurface : public CBreakable
{
	[[no_unique_address]] ks::kind_stamp< CBreakableSurface > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CBreakableSurface();
	~CBreakableSurface();
private:
	[[= ks::reflect::NetTable{ .name = "DT_BreakableSurface" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBreakableSurface, CBreakable );
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

public:
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nNumWide{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nNumHigh{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flPanelWidth{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flPanelHeight{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vNormal{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vCorner{ this };
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bIsBroken{ this };
	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "surfacetype" } ]] ks::net::var< ShatterSurface_t > m_nSurfaceType{ this };
	int					m_nNumBrokenPanes;
	float				m_flSupport[MAX_NUM_PANELS][MAX_NUM_PANELS]; //UNDONE: allocate dynamically?

	[[= ks::reflect::Key{ .name = "fragility" } ]] int					m_nFragility;
	[[= ks::reflect::Key{ .name = "lowerleft" } ]] Vector				m_vLLVertex;
	[[= ks::reflect::Key{ .name = "upperleft" } ]] Vector				m_vULVertex;
	[[= ks::reflect::Key{ .name = "lowerright" } ]] Vector				m_vLRVertex;
	[[= ks::reflect::Key{ .name = "upperright" } ]] Vector				m_vURVertex;
	[[= ks::reflect::Key{ .name = "error" } ]] int					m_nQuadError;

	void			SurfaceTouch( CBaseEntity *pOther );
	void			PanePos(const Vector &vPos, float *flWidth, float *flHeight);

	bool			IsBroken(int nWidth, int nHeight);
	void			SetSupport(int w, int h, float support);

	float			GetSupport(int nWidth, int nHeight);
	float			RecalcSupport(int nWidth, int nHeight);

	void			BreakPane(int nWidth, int nHeight);
	void			DropPane(int nWidth, int nHeight);
	bool			ShatterPane(int nWidth, int nHeight, const Vector &force, const Vector &vForcePos);
	void			BreakAllPanes(void);

	void			CreateShards(const Vector &vBreakPos, const QAngle &vAngles,
								 const Vector &vForce,	  const Vector &vForcePos,
								 float flWidth,			  float flHeight,
								 int   nShardSize);

	void			Spawn_Impl(void);
	void			Precache_Impl(void);
	void			Die( CBaseEntity *pBreaker, const Vector &vAttackDir );
	void			BreakThink(void);
	void			Event_Killed( CBaseEntity *pInflictor, CBaseEntity *pAttacker, float flDamage, int bitsDamageType );
	void			TraceAttack_Impl( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );
	int				OnTakeDamage_Impl( const CTakeDamageInfo &info );
	[[= ks::reflect::Input{ .name = "Shatter", .type = FIELD_VECTOR } ]] void			InputShatter( inputdata_t &inputdata );
	void			VPhysicsCollision_Impl( int index, gamevcollisionevent_t *pEvent );
private:
	// One bit per pane
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::array< bool, MAX_NUM_PANELS * MAX_NUM_PANELS > m_RawPanelBitVec{ this };
};





