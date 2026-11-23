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
#include "shareddefs.h"
#include "cmodel.h"
#include "ispatialpartition.h"
#include "vphysics/object_hash.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "rope_shared.h"
#include "videocfg/videocfg.h"
module ks.server:effects;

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
import ks.core.color;
import ks.core.dbg;
import ks.tier1.memstack;
import ks.tier1.generichash;
import ks.tier1.vector_ops;
import ks.tier1.icvar;
import ks.tier1.registry;
import ks.math.pfns;
import ks.vstdlib.callqueue;
import :animating;
import :combat_character;
import :core_types;
import :entity;
import :entity_core;
import :entity_handle;
import :env;
import :game_system;
import :player;
import :sound;

using namespace ::ks::reflect;

// Defined later in this partition, named earlier through pointers.
class CFishPool;
class CSprite;


// declarations / purview macros repeated from their home partition

//=========================================================
//=========================================================
class CWaterBullet : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CWaterBullet > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_WaterBullet" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CWaterBullet, CBaseAnimating );

public:
	void Precache_Impl();
	void Spawn( const Vector &vecOrigin, const Vector &vecDir );
	void Touch_Impl( CBaseEntity *pOther );
	void BulletThink();

	DECLARE_SERVERCLASS();
};


// Purpose: Namespace for functions having to do with WC Edit mode



//=============================================================================
//	>> NWCEdit
//=============================================================================
namespace NWCEdit
{
	void	RememberEntityPosition( CBaseEntity *pEntity );
	void	UpdateEntityPosition( CBaseEntity *pEntity );
};






// Particle system entities can derive from this to handle some of the mundane
// functionality of hooking into the engine's entity system.

class CBaseParticleEntity : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CBaseParticleEntity > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BaseParticleEntity" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CBaseParticleEntity, CBaseEntity );
	DECLARE_PREDICTABLE();
	DECLARE_NETWORKCLASS();

	CBaseParticleEntity();
	~CBaseParticleEntity();

	// CBaseEntity overrides.
public:
	 int		UpdateTransmitState_Impl( void );	

	 void	Activate_Impl();
	 void	Think_Impl();	

public:
	void			FollowEntity(CBaseEntity *pEntity);
	
	// UTIL_Remove will be called after the specified amount of time.
	// If you pass in -1, the entity will never go away automatically.
	void			SetLifetime(float lifetime);

private:
	CBaseParticleEntity( const CBaseParticleEntity & ); // not defined, not accessible
};


// PlayerUse defines


inline constexpr auto PLAYER_USE_RADIUS = 80.f;

inline constexpr auto PLAYER_USE_BOT_RADIUS = 140.f;

inline constexpr auto CONE_45_DEGREES = 0.707f;

inline constexpr auto CONE_15_DEGREES = 0.9659258f;

inline constexpr auto CONE_90_DEGREES = 0;

// entity messages
inline constexpr auto UPDATE_PLAYER_RADAR = 2;

inline constexpr auto DEATH_ANIMATION_TIME = 3.0f;

// multiplayer only
inline constexpr auto NOINTERP_PARITY_MAX = 4;

inline constexpr auto NOINTERP_PARITY_MAX_BITS = 2;

class CFish : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CFish > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_CFish", .base = false } ]]
	[[= ks::reflect::From<"m_nModelIndex", ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex }>{} ]]
	[[= ks::reflect::From<"m_lifeState", ks::reflect::Net{ .bits = -1 }>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFish, CBaseAnimating );
	DECLARE_SERVERCLASS();

	CFish( void );
	~CFish();

	void Initialize( CFishPool *pool, unsigned int id );
	
	void Spawn_Impl( void );

	void Event_Killed_Impl( const CTakeDamageInfo &info );
	void Touch_Impl( CBaseEntity *other );			///< in contact with "other"

	void Update( float deltaT );						///< invoked each server tick

	void FlockTo( CFish *other, float amount );			///< influence my motion to flock with other nearby fish
	float Avoid( void );
	void Panic( void );									///< panic for awhile

	void ResetVisible( void );							///< zero the visible vector
	void AddVisible( CFish *fish );						///< add this fish to our visible vector

private:
	friend void SendProxy_FishOriginX( const SendProp *pProp, const void *pStruct, const void *pData, DVariant *pOut, int iElement, int objectID );
	friend void SendProxy_FishOriginY( const SendProp *pProp, const void *pStruct, const void *pData, DVariant *pOut, int iElement, int objectID );

	CHandle<CFishPool> m_pool;							///< the pool we are in
	unsigned int m_id;									///< our unique ID

	[[= ks::reflect::Net{ .bits = 7, .low = -255.0f, .high = 255.0f } ]] ks::net::var< float > m_x{ this };							///< have to send position coordinates separately since Z is unused
	[[= ks::reflect::Net{ .bits = 7, .low = -255.0f, .high = 255.0f } ]] ks::net::var< float > m_y{ this };							///< have to send position coordinates separately since Z is unused
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD } ]] ks::net::var< float > m_z{ this };							///< only sent once since fish always swim at the same depth

	[[= ks::reflect::Net{ .bits = 7, .low = 0.0f, .high = 360.0f } ]] [[= ks::reflect::Proxy<SendProxy_FishAngle, ks::reflect::WireSide::Send>{} ]] ks::net::var< float > m_angle{ this };						///< only yaw changes
	float m_angleChange;
	Vector m_forward;
	Vector m_perp;

	[[= ks::reflect::Net{ .bits = -1, .low = 0.0f, .high = kHighDefault, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_poolOrigin{ this };				///< used to efficiently network our relative position
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_waterLevel{ this };

	float m_speed;
	float m_desiredSpeed;

	float m_calmSpeed;									///< speed the fish moves when calm
	float m_panicSpeed;									///< speed the fish moves when panicked

	float m_avoidRange;									///< range to avoid obstacles

	CountdownTimer m_turnTimer;							///< every so often our turn preference changes
	bool m_turnClockwise;								///< if true this fish prefers to turn clockwise, else CCW
	
	CountdownTimer m_goTimer;							///< start the fish moving when timer elapses
	CountdownTimer m_moveTimer;							///< dont decay speed while we are moving
	CountdownTimer m_panicTimer;						///< if active, fish is panicked
	CountdownTimer m_disperseTimer;						///< initial non-flocking time

	std::vector< CFish * > m_visible;					///< vector of fish that we can see
};

class CFishPool : public CBaseEntity, public CGameEventListener
{
	[[no_unique_address]] ks::kind_stamp< CFishPool > m_kindStamp{ this };
public:
	DECLARE_CLASS( CFishPool, CBaseEntity );

	CFishPool( void );

	void Spawn_Impl();

	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );

	void FireGameEvent( IGameEvent *event );

	void Update( void );					///< invoked each server tick

	float GetWaterLevel( void ) const;		///< return Z coordinate of water in world coords
	float GetMaxRange( void ) const;		///< return how far a fish is allowed to wander

private:
	int m_fishCount;						///< number of fish in the pool
	float m_maxRange;						///< how far a fish is allowed to wander
	float m_swimDepth;						///< the depth the fish swim below the water surface

	float m_waterLevel;						///< Z of water surface

	bool m_isDormant;

	std::vector< CHandle<CFish> > m_fishes;	///< vector of all fish in this pool

	CountdownTimer m_visTimer;				///< for throttling line of sight checks between all fish
};





class MovieExplosion : public CBaseParticleEntity
{
	[[no_unique_address]] ks::kind_stamp< MovieExplosion > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_MovieExplosion" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( MovieExplosion, CBaseParticleEntity );
	DECLARE_SERVERCLASS();

	static MovieExplosion* CreateMovieExplosion(const Vector &pos);
};

//-----------------------------------------------------------------------------
// TF Concepts
//-----------------------------------------------------------------------------
inline constexpr auto MP_CONCEPT_NONE = -1;

enum
{
	MP_CONCEPT_FIREWEAPON = 0,				// "TLK_FIREWEAPON"
	MP_CONCEPT_HURT,						// "TLK_HURT"
	MP_CONCEPT_PLAYER_EXPRESSION,			// "TLK_PLAYER_EXPRESSION"
	MP_CONCEPT_WINDMINIGUN,					// "TLK_WINDMINIGUN"
	MP_CONCEPT_FIREMINIGUN,					// "TLK_FIREMINIGUN"
	MP_CONCEPT_PLAYER_MEDIC,				// "TLK_PLAYER_MEDIC"
	MP_CONCEPT_DETONATED_OBJECT,			// "TLK_DETONATED_OBJECT"
	MP_CONCEPT_KILLED_PLAYER,				// "TLK_KILLED_PLAYER"
	MP_CONCEPT_KILLED_OBJECT,				// "TLK_KILLED_OBJECT"
	MP_CONCEPT_PLAYER_PAIN,					// "TLK_PLAYER_PAIN"
	MP_CONCEPT_PLAYER_ATTACKER_PAIN,		// "TLK_PLAYER_ATTACKER_PAIN"
	MP_CONCEPT_PLAYER_TAUNT,				// "TLK_PLAYER_TAUNT"
	MP_CONCEPT_PLAYER_HELP,					// "TLK_PLAYER_HELP"
	MP_CONCEPT_PLAYER_GO,					// "TLK_PLAYER_GO"
	MP_CONCEPT_PLAYER_MOVEUP,				// "TLK_PLAYER_MOVEUP"
	MP_CONCEPT_PLAYER_LEFT,					// "TLK_PLAYER_LEFT"
	MP_CONCEPT_PLAYER_RIGHT,				// "TLK_PLAYER_RIGHT"
	MP_CONCEPT_PLAYER_YES,					// "TLK_PLAYER_YES"
	MP_CONCEPT_PLAYER_NO,					// "TLK_PLAYER_NO"
	MP_CONCEPT_PLAYER_INCOMING,				// "TLK_PLAYER_INCOMING"
	MP_CONCEPT_PLAYER_CLOAKEDSPY,			// "TLK_PLAYER_CLOAKEDSPY"
	MP_CONCEPT_PLAYER_SENTRYAHEAD,			// "TLK_PLAYER_SENTRYAHEAD"
	MP_CONCEPT_PLAYER_TELEPORTERHERE,		// "TLK_PLAYER_TELEPORTERHERE"
	MP_CONCEPT_PLAYER_DISPENSERHERE,		// "TLK_PLAYER_DISPENSERHERE"
	MP_CONCEPT_PLAYER_SENTRYHERE,			// "TLK_PLAYER_SENTRYHERE"
	MP_CONCEPT_PLAYER_ACTIVATECHARGE,		// "TLK_PLAYER_ACTIVATECHARGE"
	MP_CONCEPT_PLAYER_CHARGEREADY,			// "TLK_PLAYER_CHARGEREADY"
	MP_CONCEPT_PLAYER_TAUNTS,				// "TLK_PLAYER_TAUNTS"	
	MP_CONCEPT_PLAYER_BATTLECRY,			// "TLK_PLAYER_BATTLECRY"
	MP_CONCEPT_PLAYER_CHEERS,				// "TLK_PLAYER_CHEERS"
	MP_CONCEPT_PLAYER_JEERS,				// "TLK_PLAYER_JEERS"
	MP_CONCEPT_PLAYER_POSITIVE,				// "TLK_PLAYER_POSITIVE"
	MP_CONCEPT_PLAYER_NEGATIVE,				// "TLK_PLAYER_NEGATIVE"
	MP_CONCEPT_PLAYER_NICESHOT,				// "TLK_PLAYER_NICESHOT"
	MP_CONCEPT_PLAYER_GOODJOB,				// "TLK_PLAYER_GOODJOB"
	MP_CONCEPT_MEDIC_STARTEDHEALING,		// "TLK_MEDIC_STARTEDHEALING"
	MP_CONCEPT_MEDIC_CHARGEREADY,			// "TLK_MEDIC_CHARGEREADY"
	MP_CONCEPT_MEDIC_STOPPEDHEALING,		// "TLK_MEDIC_STOPPEDHEALING"
	MP_CONCEPT_MEDIC_CHARGEDEPLOYED,		// "TLK_MEDIC_CHARGEDEPLOYED"
	MP_CONCEPT_FLAGPICKUP,					// "TLK_FLAGPICKUP"
	MP_CONCEPT_FLAGCAPTURED,				// "TLK_FLAGCAPTURED"
	MP_CONCEPT_ROUND_START,					// "TLK_ROUND_START"
	MP_CONCEPT_SUDDENDEATH_START,			// "TLK_SUDDENDEATH_START"
	MP_CONCEPT_ONFIRE,						// "TLK_ONFIRE"
	MP_CONCEPT_STALEMATE,					// "TLK_STALEMATE"
	MP_CONCEPT_BUILDING_OBJECT,				// "TLK_BUILDING_OBJECT"
	MP_CONCEPT_LOST_OBJECT,					// "TLK_LOST_OBJECT"
	MP_CONCEPT_SPY_SAPPER,					// "TLK_SPY_SAPPER"
	MP_CONCEPT_TELEPORTED,					// "TLK_TELEPORTED"
	MP_CONCEPT_LOST_CONTROL_POINT,			// "TLK_LOST_CONTROL_POINT"
	MP_CONCEPT_CAPTURED_POINT,				// "TLK_CAPTURED_POINT"
	MP_CONCEPT_CAPTURE_BLOCKED,				// "TLK_CAPTURE_BLOCKED"
	MP_CONCEPT_HEALTARGET_STARTEDHEALING,	// "TLK_HEALTARGET_STARTEDHEALING"
	MP_CONCEPT_HEALTARGET_CHARGEREADY,		// "TLK_HEALTARGET_CHARGEREADY"
	MP_CONCEPT_HEALTARGET_STOPPEDHEALING,	// "TLK_HEALTARGET_STOPPEDHEALING"
	MP_CONCEPT_HEALTARGET_CHARGEDEPLOYED,	// "TLK_HEALTARGET_CHARGEDEPLOYED"
	MP_CONCEPT_MINIGUN_FIREWEAPON,			// "TLK_MINIGUN_FIREWEAPON"
	MP_CONCEPT_DIED,						// "TLK_DIED"
	MP_CONCEPT_PLAYER_THANKS,				// "TLK_PLAYER_THANKS"
	MP_CONCEPT_CART_MOVING_FORWARD,			// "TLK_CART_MOVING_FORWARD"
	MP_CONCEPT_CART_MOVING_BACKWARD,		// "TLK_CART_MOVING_BACKWARD"
	MP_CONCEPT_CART_STOP,					// "TLK_CART_STOP"
	MP_CONCEPT_ATE_FOOD,					// "TLK_ATE_FOOD"
	MP_TF_CONCEPT_COUNT

	// Other MP_CONCEPT_* start he using MP_TF_CONCEPT_COUNT + 1 as start.
};

extern const char *g_pszMPConcepts[];

int GetMPConceptIndexFromString( const char *pszConcept );











extern ConVar mp_restartgame;

extern ConVar mp_waitingforplayers_time;

extern ConVar mp_waitingforplayers_restart;

extern ConVar mp_waitingforplayers_cancel;

extern ConVar mp_clan_readyrestart;

extern ConVar mp_clan_ready_signal;

extern ConVar nextlevel;

inline constexpr auto VOICE_COMMAND_MAX_SUBTITLE_DIST = 1900;

inline constexpr auto MAX_SPEAK_CONCEPT_LEN = 64;

inline constexpr auto MAX_VOICE_COMMAND_SUBTITLE = 256;

extern ConVar mp_timelimit;

// I've seen CBeams glitter in the dark near Tannhauser gate...
class CBeam : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CBeam > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CBeam();
private:
	[[= ks::reflect::NetTable{ .name = "DT_Beam", .base = false } ]]
	[[= ks::reflect::From<"m_nRenderFX", ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_nRenderMode", ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_nModelIndex", ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex }>{} ]]
	// The remaining inherited props differ by side in the member they read and in their proxy, and a
	// class-level annotation may be guarded where a member-level one may not.
	[[= ks::reflect::From<"m_clrRender", ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED | SPROP_CHANGES_OFTEN }, SendProxy_Color32ToInt32>{} ]]
	[[= ks::reflect::From<"m_vecOrigin", ks::reflect::Net{ .bits = 19, .low = MIN_COORD_INTEGER, .high = MAX_COORD_INTEGER, .flags = SPROP_CHANGES_OFTEN, .enc = ks::reflect::WireEnc::Vector }>{} ]]
	[[= ks::reflect::From<"m_hMoveParent", ks::reflect::Net{ .wire = "moveparent" }>{} ]]
	[[= ks::reflect::PredFrom<"m_nRenderFX", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_nRenderMode", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_clrRender", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_nModelIndex", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_MODELINDEX } >{} ]]
	[[= ks::reflect::PredFrom<"m_vecOrigin", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = 0.125f } >{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBeam, CBaseEntity );
public:
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
	DECLARE_DATADESC();

	CBeam();

	 void SetModel_Impl( const char *szModelName );

	void	Spawn_Impl( void );
	void	Precache_Impl( void );
	int		ObjectCaps_Impl( void );
	void	SetTransmit_Impl( CCheckTransmitInfo *pInfo, bool bAlways );
	int		UpdateTransmitState_Impl( void );
	int		ShouldTransmit_Impl( const CCheckTransmitInfo *pInfo );

	 int DrawDebugTextOverlays_Impl(void);

	// These functions are here to show the way beams are encoded as entities.
	// Encoding beams as entities simplifies their management in the client/server architecture
	void SetType( int type );
	void SetBeamFlags( int flags );
	void SetBeamFlag( int flag );
	
	// NOTE: Start + End Pos are specified in *relative* coordinates 
	void SetStartPos( const Vector &pos );
	void SetEndPos( const Vector &pos );

	// This will change things so the abs position matches the requested spot
	void SetAbsStartPos( const Vector &pos );
	void SetAbsEndPos( const Vector &pos );

	const Vector &GetAbsStartPos( void ) const;
	const Vector &GetAbsEndPos( void ) const;

	void SetStartEntity( CBaseEntity *pEntity );
	void SetEndEntity( CBaseEntity *pEntity );

	void SetStartAttachment( int attachment );
	void SetEndAttachment( int attachment );

	void SetTexture( int spriteIndex );
	void SetHaloTexture( int spriteIndex );
	void SetHaloScale( float haloScale );
	void SetWidth( float width );
	void SetEndWidth( float endWidth );
	void SetFadeLength( float fadeLength );
	void SetNoise( float amplitude );
	void SetColor( int r, int g, int b );
	void SetBrightness( int brightness );
	void SetFrame( float frame );
	void SetScrollRate( int speed );
	void SetFireTime( float flFireTime );
	void SetFrameRate( float flFrameRate ) { m_flFrameRate = flFrameRate; }

	void TurnOn( void );
	void TurnOff( void );

	int	GetType( void ) const;
	int	GetBeamFlags( void ) const;
	CBaseEntity* GetStartEntityPtr( void ) const;
	int	GetStartEntity( void ) const;
	CBaseEntity* GetEndEntityPtr( void ) const;
	int	GetEndEntity( void ) const;
	int GetStartAttachment() const;
	int GetEndAttachment() const;

	 const Vector &WorldSpaceCenter_Impl( void ) const;

	int GetTexture( void );
	int GetHaloTexture( void ) const;
	float GetWidth( void ) const;
	float GetEndWidth( void ) const;
	float GetFadeLength( void ) const;
	float GetNoise( void ) const;
	float GetHaloScale( void ) const;
	int GetBrightness( void ) const;
	float GetFrame( void ) const;
	float GetScrollRate( void ) const;
	float GetHDRColorScale( void ) const;
	void SetHDRColorScale( float flScale ) { m_flHDRColorScale = flScale; }

	// Call after you change start/end positions
	void		RelinkBeam( void );

	void		DoSparks( const Vector &start, const Vector &end );
	CBaseEntity *RandomTargetname( const char *szName );
	void		BeamDamage( trace_t *ptr );
	// Init after BeamCreate()
	void		BeamInit( const char *pSpriteName, float width );
	void		PointsInit( const Vector &start, const Vector &end );
	void		PointEntInit( const Vector &start, CBaseEntity *pEndEntity );
	void		EntsInit( CBaseEntity *pStartEntity, CBaseEntity *pEndEntity );
	void		LaserInit( CBaseEntity *pStartEntity, CBaseEntity *pEndEntity );
	void		HoseInit( const Vector &start, const Vector &direction );
	void		SplineInit( int nNumEnts, CBaseEntity** pEntList, int *attachment  );

	// Input handlers

	static CBeam *BeamCreate( const char *pSpriteName, float width );
	static CBeam *BeamCreatePredictable( const char *module, int line, bool persist, const char *pSpriteName, float width, CBasePlayer *pOwner );

	void LiveForTime( float time );
	void BeamDamageInstant( trace_t *ptr, float damage );

	const char * GetDecalName( void );
	const char * GetDecalName_Impl( void ) { return "BigShot"; }

	// specify whether the beam should always go all the way to 
	// the end point, or clip against geometry, or clip against
	// geometry and NPCs. This is only used by env_beams at present, but
	// need to be in this CBeam because of the way it affects drawing.
	enum BeamClipStyle_t
	{
		kNOCLIP = 0, // don't clip (default)
		kGEOCLIP = 1,
		kMODELCLIP = 2,

		kBEAMCLIPSTYLE_NUMBITS = 2, //< number of bits needed to represent this object
	};

	inline BeamClipStyle_t GetClipStyle() const { return m_nClipStyle; }

protected:
	[[= ks::reflect::Net{ .bits = 10, .low = -25.0f, .high = 25.0f, .flags = SPROP_ROUNDUP } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_flFrameRate{ this };
	[[= ks::reflect::Net{ .bits = 0, .low = 0.0f, .high = 100.0f, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "HDRColorScale" } ]] ks::net::var< float > m_flHDRColorScale{ this };
	float		m_flFireTime;
	[[= ks::reflect::Key{ .name = "damage" } ]] float		m_flDamage;			// Damage per second to touchers.
	[[= ks::reflect::Net{ .bits = 5, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_nNumBeamEnts{ this };

private:
	[[= ks::reflect::Input{ .name = "Noise", .type = FIELD_FLOAT } ]] void InputNoise( inputdata_t &inputdata );
 	[[= ks::reflect::Input{ .name = "Width", .type = FIELD_FLOAT } ]] void InputWidth( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ColorRedValue", .type = FIELD_FLOAT } ]] void InputColorRedValue( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ColorBlueValue", .type = FIELD_FLOAT } ]] void InputColorBlueValue( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ColorGreenValue", .type = FIELD_FLOAT } ]] void InputColorGreenValue( inputdata_t &inputdata );

	// Beam Data Elements
	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_nHaloIndex{ this };
	// 3 == Q_log2( NUM_BEAM_TYPES ) + 1, which is not a constant expression: Q_log2 is a function.
	[[= ks::reflect::Net{ .bits = 3, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_nBeamType{ this };
	[[= ks::reflect::Net{ .bits = NUM_BEAM_FLAGS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nBeamFlags{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::array< EHANDLE, MAX_BEAM_ENTS > m_hAttachEntity{ this };
	[[= ks::reflect::Net{ .bits = ATTACHMENT_INDEX_BITS, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::array< int, MAX_BEAM_ENTS > m_nAttachIndex{ this };
	[[= ks::reflect::Net{ .bits = 10, .low = 0.0f, .high = MAX_BEAM_WIDTH, .flags = SPROP_ROUNDUP } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_fWidth{ this };
	[[= ks::reflect::Net{ .bits = 10, .low = 0.0f, .high = MAX_BEAM_WIDTH, .flags = SPROP_ROUNDUP } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_fEndWidth{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_fFadeLength{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_fHaloScale{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = 0.0f, .high = MAX_BEAM_NOISEAMPLITUDE, .flags = SPROP_ROUNDDOWN } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_fAmplitude{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = 0.0f, .high = 256.0f, .flags = SPROP_ROUNDDOWN } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_fStartFrame{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = 0.0f, .high = MAX_BEAM_SCROLLSPEED, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Proxy<RecvProxy_Beam_ScrollSpeed, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] [[= ks::reflect::Key{ .name = "ScrollSpeed", .input = true } ]] ks::net::var< float > m_fSpeed{ this };
	[[= ks::reflect::Net{ .bits = 20, .low = 0.0f, .high = 256.0f, .flags = SPROP_ROUNDDOWN | SPROP_CHANGES_OFTEN } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_flFrame{ this };
	[[= ks::reflect::Net{ .bits = kBEAMCLIPSTYLE_NUMBITS + 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< BeamClipStyle_t > m_nClipStyle{ this };

	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = 0.125f } ]] ks::net::vec< Vector > m_vecEndPos{ this };

	EHANDLE		m_hEndEntity;

	[[= ks::reflect::Key{ .name = "dissolvetype" } ]] int			m_nDissolveType;
};

	 

bool IsStaticPointEntity( CBaseEntity *pEnt );

// Macro to wrap creation
template <typename T1, typename T2, typename T3>
inline auto BEAM_CREATE_PREDICTABLE( T1 name, T2 width, T3 player, std::source_location loc = std::source_location::current() )
{
	return CBeam::BeamCreatePredictable( loc.file_name(), static_cast<int>( loc.line() ), false, name, width, player );
}

template <typename T1, typename T2, typename T3>
inline auto BEAM_CREATE_PREDICTABLE_PERSIST( T1 name, T2 width, T3 player, std::source_location loc = std::source_location::current() )
{
	return CBeam::BeamCreatePredictable( loc.file_name(), static_cast<int>( loc.line() ), true, name, width, player );
}

// Beam types, encoded as a byte
enum 
{
	BEAM_POINTS = 0,
	BEAM_ENTPOINT,
	BEAM_ENTS,
	BEAM_HOSE,
	BEAM_SPLINE,
	BEAM_LASER,
	NUM_BEAM_TYPES
};



//-----------------------------------------------------------------------------
// Bullet types
//-----------------------------------------------------------------------------

// -----------------------------------------
//	Sounds
// -----------------------------------------


extern void	SpawnBlood(Vector vecSpot, const Vector &vecDir, int bloodColor, float flDamage);













extern void OnBaseCombatWeaponCreated( CBaseCombatWeapon * );

extern void OnBaseCombatWeaponDestroyed( CBaseCombatWeapon * );











// DT_BaseCombatWeapon receives m_iState through this; it is defined in the client half of
// basecombatweapon_shared.cpp.

// How many times to display altfire hud hints (per weapon)
inline constexpr auto WEAPON_ALTFIRE_HUD_HINT_COUNT = 1;

inline constexpr auto WEAPON_RELOAD_HUD_HINT_COUNT = 1;

inline constexpr auto SF_WEAPON_START_CONSTRAINED = (1<<0);

inline constexpr auto SF_WEAPON_NO_PLAYER_PICKUP = (1<<1);

inline constexpr auto SF_WEAPON_NO_PHYSCANNON_PUNT = (1<<2);

//Percent
inline constexpr auto CLIP_PERC_THRESHOLD = 0.75f;


inline constexpr auto MWHEEL_UP = 1;

inline constexpr auto MWHEEL_DOWN = -1;

// -----------------------------------------
//	Vector cones
// -----------------------------------------
// VECTOR_CONE_PRECALCULATED - this resolves to vec3_origin, but adds some
// context indicating that the person writing the code is not allowing
// FireBullets() to modify the direction of the shot because the shot direction
// being passed into the function has already been modified by another piece of
// code and should be fired as specified. See GetActualShotTrajectory(). 

// NOTE: The way these are calculated is that each component == sin (degrees/2)
inline const auto VECTOR_CONE_1DEGREES = Vector( 0.00873, 0.00873, 0.00873 );

inline const auto VECTOR_CONE_2DEGREES = Vector( 0.01745, 0.01745, 0.01745 );

inline const auto VECTOR_CONE_3DEGREES = Vector( 0.02618, 0.02618, 0.02618 );

inline const auto VECTOR_CONE_4DEGREES = Vector( 0.03490, 0.03490, 0.03490 );

inline const auto VECTOR_CONE_5DEGREES = Vector( 0.04362, 0.04362, 0.04362 );

inline const auto VECTOR_CONE_6DEGREES = Vector( 0.05234, 0.05234, 0.05234 );

inline const auto VECTOR_CONE_7DEGREES = Vector( 0.06105, 0.06105, 0.06105 );

inline const auto VECTOR_CONE_9DEGREES = Vector( 0.07846, 0.07846, 0.07846 );

inline const auto VECTOR_CONE_10DEGREES = Vector( 0.08716, 0.08716, 0.08716 );

inline const auto VECTOR_CONE_20DEGREES = Vector( 0.17365, 0.17365, 0.17365 );

//-----------------------------------------------------------------------------
// Purpose: Base weapon class, shared on client and server
//-----------------------------------------------------------------------------


// temp states for modular weapon body groups
inline constexpr auto MODULAR_BODYGROUPS_DEFAULT_NONE_SET = 0;

inline constexpr auto MODULAR_BODYGROUPS_NONE_AVAILABLE = 1;

inline constexpr auto MODULAR_BODYGROUPS_RANDOMIZED = 2;

//-----------------------------------------------------------------------------
// Particle trail info
//-----------------------------------------------------------------------------
struct EntityParticleTrailInfo_t : public CEmbeddedNetworkVar
{
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~EntityParticleTrailInfo_t();
	[[= ks::reflect::NetTable{ .name = "DT_EntityParticleTrailInfo", .base = false } ]]
	[[= ks::reflect::From<"m_flLifetime", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_flStartSize", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_flEndSize", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE }>{} ]]
	static constexpr bool ks_class = true;

	EntityParticleTrailInfo_t();

	DECLARE_CLASS_NOBASE( EntityParticleTrailInfo_t );
	DECLARE_SIMPLE_DATADESC();

	[[= ks::reflect::Key{ .name = "ParticleTrailMaterial" } ]] string_t m_strMaterialName;
	[[= ks::reflect::Key{ .name = "ParticleTrailLifetime" } ]] ks::net::var< float > m_flLifetime{ this };
	[[= ks::reflect::Key{ .name = "ParticleTrailStartSize" } ]] ks::net::var< float > m_flStartSize{ this };
	[[= ks::reflect::Key{ .name = "ParticleTrailEndSize" } ]] ks::net::var< float > m_flEndSize{ this };
};

class CEnvLaser : public CBeam
{
	[[no_unique_address]] ks::kind_stamp< CEnvLaser > m_kindStamp{ this };
	DECLARE_CLASS( CEnvLaser, CBeam );
public:
	void	Spawn_Impl( void );
	void	Precache_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool	KeyValue_Impl( const char *szKeyName, const char *szValue );

	void	TurnOn( void );
	void	TurnOff( void );
	int		IsOn( void );

	void	FireAtPoint( trace_t &point );
	void	StrikeThink( void );

	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void InputTurnOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void InputTurnOff( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );

	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "LaserTarget" } ]] string_t m_iszLaserTarget;	// Name of entity or entities to strike at, randomly picked if more than one match.
	CSprite	*m_pSprite;
	[[= ks::reflect::Key{ .name = "EndSprite" } ]] string_t m_iszSpriteName;
	Vector  m_firePosition;

	[[= ks::reflect::Key{ .name = "framestart" } ]] float	m_flStartFrame;
};





inline constexpr auto SF_MESSAGE_ONCE = 0x0001; // Fade in, not out

inline constexpr auto SF_MESSAGE_ALL = 0x0002; // Send to all clients

//==================================================
// CFire
//==================================================

enum fireType_e
{
	FIRE_NATURAL = 0,
	FIRE_PLASMA,
};

//==================================================

// NPCs and grates do not prevent fire from travelling
inline constexpr auto MASK_FIRE_SOLID = ( MASK_SOLID & (~(CONTENTS_MONSTER|CONTENTS_GRATE)) );

//==================================================
// FireSystem
//==================================================
bool FireSystem_StartFire( const Vector &position, float fireHeight, float attack, float fuel, int flags, CBaseEntity *owner, fireType_e type = FIRE_NATURAL);

void FireSystem_ExtinguishInRadius( const Vector &origin, float radius, float rate );

void FireSystem_AddHeatInRadius( const Vector &origin, float radius, float heat );

bool FireSystem_GetFireDamageDimensions( CBaseEntity *pFire, Vector *pFireMins, Vector *pFireMaxs );




//==================================================
// CBaseFire
//==================================================

//NOTENOTE: Reserved for all descendants
inline constexpr auto bitsFIRE_NONE = 0x00000000;

inline constexpr auto bitsFIRE_ACTIVE = 0x00000001;

class CBaseFire : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CBaseFire > m_kindStamp{ this };
public:
	DECLARE_CLASS( CBaseFire, CBaseEntity );

	CBaseFire( void );
	~CBaseFire( void );

	void Scale( float size, float time );
	void Scale( float start, float size, float time );
	void Enable( int state = true );
	void Enable_Impl( int state = true );

	//Client-side
	ks::net::var< float > m_flStartScale{ this };
	ks::net::var< float > m_flScale{ this };
	ks::net::var< float > m_flScaleTime{ this };
	ks::net::var< int > m_nFlags{ this };
};

//==================================================
// CFireSmoke
//==================================================

//NOTENOTE: Mirrored in cl_dll/c_fire_smoke.cpp
inline constexpr auto bitsFIRESMOKE_SMOKE = 0x00000002;

inline constexpr auto bitsFIRESMOKE_SMOKE_COLLISION = 0x00000004;

inline constexpr auto bitsFIRESMOKE_GLOW = 0x00000008;

inline constexpr auto bitsFIRESMOKE_VISIBLE_FROM_ABOVE = 0x00000010;

class CFireSmoke : public CBaseFire
{
	[[no_unique_address]] ks::kind_stamp< CFireSmoke > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_FireSmoke" } ]]
	[[= ks::reflect::From<"m_flStartScale", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_flScale", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_flScaleTime", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_nFlags", ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED }>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFireSmoke, CBaseFire );

	CFireSmoke( void );
	~CFireSmoke( void );

	void	Spawn_Impl();
	void	Precache_Impl();
	void	EnableSmoke( int state = true );
	void	EnableGlow( int state = true );
	void	EnableVisibleFromAbove( int state = true );
	
	DECLARE_SERVERCLASS();

public:

	//Client-side
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nFlameModelIndex{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nFlameFromAboveModelIndex{ this };

	//Server-side
};

//-----------------------------------------------------------------------------
// Spawns particles after  the entity
//-----------------------------------------------------------------------------
class CEntityParticleTrail : public CBaseParticleEntity
{
	[[no_unique_address]] ks::kind_stamp< CEntityParticleTrail > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CEntityParticleTrail();
	~CEntityParticleTrail();
private:
	[[= ks::reflect::NetTable{ .name = "DT_EntityParticleTrail" } ]]
	[[= ks::reflect::From<"m_Info", ks::reflect::Net{}>{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CEntityParticleTrail, CBaseParticleEntity );
	DECLARE_SERVERCLASS();

public:
	static CEntityParticleTrail	*Create( CBaseEntity *pTarget, const EntityParticleTrailInfo_t &info, CBaseEntity *pConstraint );
	static void Destroy( CBaseEntity *pTarget, const EntityParticleTrailInfo_t &info );

	void Spawn_Impl();
	void UpdateOnRemove_Impl();

	// Force our constraint entity to be trasmitted
	void SetTransmit_Impl( CCheckTransmitInfo *pInfo, bool bAlways );

	// Clean up when the entity goes away.
	void NotifySystemEvent_Impl( CBaseEntity *pNotify, notify_system_event_t eventType, const notify_system_event_params_t &params );

private:
	void	AttachToEntity( CBaseEntity *pTarget );
	void	IncrementRefCount();
	void	DecrementRefCount();
	
	[[= ks::reflect::Net{ .bits = MAX_MATERIAL_STRING_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iMaterialName{ this };
	ks::net::embedded< EntityParticleTrailInfo_t > m_Info{ this };
	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_hConstraintEntity{ this };

	int	m_nRefCount;
};



//==================================================
// SmokeTrail
//==================================================

class SmokeTrail : public CBaseParticleEntity
{
	[[no_unique_address]] ks::kind_stamp< SmokeTrail > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~SmokeTrail();
private:
	[[= ks::reflect::NetTable{ .name = "DT_SmokeTrail" } ]]
	static constexpr bool ks_class = true;

	DECLARE_DATADESC();
public:
	DECLARE_CLASS( SmokeTrail, CBaseParticleEntity );
	DECLARE_SERVERCLASS();

	SmokeTrail();
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue ); 
	void					SetEmit(bool bVal);
	void					FollowEntity( CBaseEntity *pEntity, const char *pAttachmentName = nullptr);
	static	SmokeTrail*		CreateSmokeTrail();

public:
	// Effect parameters. These will assume default values but you can change them.
	[[= ks::reflect::Net{ .bits = 8, .low = 0, .high = 1, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_StartColor{ this };			// Fade between these colors.
	[[= ks::reflect::Net{ .bits = 8, .low = 0, .high = 1, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_EndColor{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "opacity" } ]] ks::net::var< float > m_Opacity{ this };

	[[= ks::reflect::Net{ .bits = 8, .low = 1, .high = 1024 } ]] [[= ks::reflect::Key{ .name = "spawnrate" } ]] ks::net::var< float > m_SpawnRate{ this };			// How many particles per second.
	[[= ks::reflect::Net{ .bits = 16, .low = 0.1, .high = 100, .flags = SPROP_ROUNDUP } ]] [[= ks::reflect::Key{ .name = "lifetime" } ]] ks::net::var< float > m_ParticleLifetime{ this };		// How long do the particles live?
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_StopEmitTime{ this };			// When do I stop emitting particles?
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "minspeed" } ]] ks::net::var< float > m_MinSpeed{ this };				// Speed range.
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "maxspeed" } ]] ks::net::var< float > m_MaxSpeed{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "startsize" } ]] ks::net::var< float > m_StartSize{ this };			// Size ramp.
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "endsize" } ]] ks::net::var< float > m_EndSize{ this };	
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "spawnradius" } ]] ks::net::var< float > m_SpawnRadius{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "mindirectedspeed" } ]] ks::net::var< float > m_MinDirectedSpeed{ this };				// Speed range.
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "maxdirectedspeed" } ]] ks::net::var< float > m_MaxDirectedSpeed{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bEmit{ this };

	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< int > m_nAttachment{ this };
};

//==================================================
// RocketTrail
//==================================================

class RocketTrail : public CBaseParticleEntity
{
	[[no_unique_address]] ks::kind_stamp< RocketTrail > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~RocketTrail();
private:
	[[= ks::reflect::NetTable{ .name = "DT_RocketTrail" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( RocketTrail, CBaseParticleEntity );
	DECLARE_SERVERCLASS();

	RocketTrail();
	void					SetEmit(bool bVal);
	void					FollowEntity( CBaseEntity *pEntity, const char *pAttachmentName = nullptr);
	static RocketTrail		*CreateRocketTrail();

public:
	// Effect parameters. These will assume default values but you can change them.
	[[= ks::reflect::Net{ .bits = 8, .low = 0, .high = 1, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_StartColor{ this };			// Fade between these colors.
	[[= ks::reflect::Net{ .bits = 8, .low = 0, .high = 1, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_EndColor{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_Opacity{ this };

	[[= ks::reflect::Net{ .bits = 8, .low = 1, .high = 1024 } ]] ks::net::var< float > m_SpawnRate{ this };			// How many particles per second.
	[[= ks::reflect::Net{ .bits = 16, .low = 0.1, .high = 100, .flags = SPROP_ROUNDUP } ]] ks::net::var< float > m_ParticleLifetime{ this };		// How long do the particles live?
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_StopEmitTime{ this };			// When do I stop emitting particles?
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_MinSpeed{ this };				// Speed range.
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_MaxSpeed{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_StartSize{ this };			// Size ramp.
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_EndSize{ this };	
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_SpawnRadius{ this };
	
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bEmit{ this };

	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< int > m_nAttachment{ this };
	
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bDamaged{ this };

	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flFlareScale{ this };			// Size of the flare
};

//==================================================
// SporeTrail
//==================================================

class SporeTrail : public CBaseParticleEntity
{
	[[no_unique_address]] ks::kind_stamp< SporeTrail > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~SporeTrail();
private:
	[[= ks::reflect::NetTable{ .name = "DT_SporeTrail" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( SporeTrail, CBaseParticleEntity );
	DECLARE_SERVERCLASS();

	SporeTrail( void );

	static SporeTrail*		CreateSporeTrail();

//Data members
public:

	[[= ks::reflect::Net{ .bits = 8, .low = 0, .high = 1, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecEndColor{ this };

	[[= ks::reflect::Net{ .bits = 8, .low = 1, .high = 1024 } ]] ks::net::var< float > m_flSpawnRate{ this };
	[[= ks::reflect::Net{ .bits = 16, .low = 0.1, .high = 100, .flags = SPROP_ROUNDUP } ]] ks::net::var< float > m_flParticleLifetime{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flStartSize{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flEndSize{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flSpawnRadius{ this };

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bEmit{ this };
};

//==================================================
// SporeExplosion
//==================================================

class SporeExplosion : public CBaseParticleEntity
{
	[[no_unique_address]] ks::kind_stamp< SporeExplosion > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~SporeExplosion();
private:
	[[= ks::reflect::NetTable{ .name = "DT_SporeExplosion" } ]]
	static constexpr bool ks_class = true;

	DECLARE_DATADESC();
public:
	DECLARE_CLASS( SporeExplosion, CBaseParticleEntity );
	DECLARE_SERVERCLASS();

	SporeExplosion( void );
	void Spawn_Impl( void );

	static SporeExplosion*		CreateSporeExplosion();

	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );

//Data members
public:

	[[= ks::reflect::Key{ .name = "startdisabled" } ]] bool m_bDisabled;

	[[= ks::reflect::Net{ .bits = 8, .low = 1, .high = 1024 } ]] [[= ks::reflect::Key{ .name = "spawnrate" } ]] ks::net::var< float > m_flSpawnRate{ this };
	[[= ks::reflect::Net{ .bits = 16, .low = 0.1, .high = 100, .flags = SPROP_ROUNDUP } ]] ks::net::var< float > m_flParticleLifetime{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flStartSize{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flEndSize{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flSpawnRadius{ this };

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bEmit{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bDontRemove{ this };
};

//==================================================
// CFireTrail
//==================================================

class CFireTrail : public CBaseParticleEntity
{
	[[no_unique_address]] ks::kind_stamp< CFireTrail > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CFireTrail();
	~CFireTrail();
private:
	[[= ks::reflect::NetTable{ .name = "DT_FireTrail" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFireTrail, CBaseParticleEntity );
	DECLARE_SERVERCLASS();

	static CFireTrail	*CreateFireTrail( void );
	void				FollowEntity( CBaseEntity *pEntity, const char *pAttachmentName );
	void				Precache_Impl( void );

	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< int > m_nAttachment{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flLifetime{ this };
};

//==================================================
// DustTrail
//==================================================

class DustTrail : public CBaseParticleEntity
{
	[[no_unique_address]] ks::kind_stamp< DustTrail > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~DustTrail();
private:
	[[= ks::reflect::NetTable{ .name = "DT_DustTrail" } ]]
	static constexpr bool ks_class = true;

	DECLARE_DATADESC();
public:
	DECLARE_CLASS( DustTrail, CBaseParticleEntity );
	DECLARE_SERVERCLASS();

	DustTrail();
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue ); 
	void					SetEmit(bool bVal);
	static	DustTrail*		CreateDustTrail();

public:
	// Effect parameters. These will assume default values but you can change them.
	[[= ks::reflect::Net{ .bits = 8, .low = 0, .high = 1, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_Color{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "opacity" } ]] ks::net::var< float > m_Opacity{ this };

	[[= ks::reflect::Net{ .bits = 8, .low = 1, .high = 1024 } ]] [[= ks::reflect::Key{ .name = "spawnrate" } ]] ks::net::var< float > m_SpawnRate{ this };			// How many particles per second.
	[[= ks::reflect::Net{ .bits = 16, .low = 0.1, .high = 100, .flags = SPROP_ROUNDUP } ]] [[= ks::reflect::Key{ .name = "lifetime" } ]] ks::net::var< float > m_ParticleLifetime{ this };		// How long do the particles live?
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_StopEmitTime{ this };			// When do I stop emitting particles?
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "minspeed" } ]] ks::net::var< float > m_MinSpeed{ this };				// Speed range.
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "maxspeed" } ]] ks::net::var< float > m_MaxSpeed{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "startsize" } ]] ks::net::var< float > m_StartSize{ this };			// Size ramp.
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "endsize" } ]] ks::net::var< float > m_EndSize{ this };	
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "spawnradius" } ]] ks::net::var< float > m_SpawnRadius{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "mindirectedspeed" } ]] ks::net::var< float > m_MinDirectedSpeed{ this };				// Speed range.
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "maxdirectedspeed" } ]] ks::net::var< float > m_MaxDirectedSpeed{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bEmit{ this };

	ks::net::var< int > m_nAttachment{ this };
};




// Purpose: Defines the server side of a steam jet particle system entity.

//==================================================
// CSmokeStack
//==================================================

class CSmokeStackLightInfo
{
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CSmokeStackLightInfo();
	~CSmokeStackLightInfo();
private:
public:
	DECLARE_CLASS_NOBASE( CSmokeStackLightInfo );
	DECLARE_SIMPLE_DATADESC();

	// The network vars below report to the smoke stack holding this light, as a change to the whole
	// entity; CSmokeStack's constructor sets it.
	CBaseEntity *m_pChainEntity = nullptr;
	void NetworkStateChanged() { m_pChainEntity->NetworkStateChanged(); }
	void NetworkStateChanged( void * ) { m_pChainEntity->NetworkStateChanged(); }

	ks::net::vec< Vector > m_vPos{ this };
	ks::net::vec< Vector > m_vColor{ this };
	ks::net::var< float > m_flIntensity{ this };
};

class CSmokeStack : public CBaseParticleEntity
{
	[[no_unique_address]] ks::kind_stamp< CSmokeStack > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_SmokeStack" } ]]
	[[= ks::reflect::From<"m_DirLight.m_vPos", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .raw = true }>{} ]]
	[[= ks::reflect::From<"m_DirLight.m_vColor", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .raw = true }>{} ]]
	[[= ks::reflect::From<"m_DirLight.m_flIntensity", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .raw = true }>{} ]]
	[[= ks::reflect::From<"m_AmbientLight.m_vPos", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .raw = true }>{} ]]
	[[= ks::reflect::From<"m_AmbientLight.m_vColor", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .raw = true }>{} ]]
	[[= ks::reflect::From<"m_AmbientLight.m_flIntensity", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .raw = true }>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CSmokeStack, CBaseParticleEntity );
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

					CSmokeStack();
					~CSmokeStack();

	void	Spawn_Impl( void );
	void	Activate_Impl();
	using BaseClass::KeyValue_Impl;
	bool	KeyValue_Impl( const char *szKeyName, const char *szValue );
	void	Precache_Impl();

protected:

	// Input handlers.
	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void	InputTurnOn(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void	InputTurnOff(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void	InputToggle(inputdata_t &data);

	void	RecalcWindVector();

// Stuff from the datatable.
public:
	[[= ks::reflect::Key{ .name = "SpreadSpeed", .input = true } ]] [[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_SpreadSpeed{ this };
	[[= ks::reflect::Key{ .name = "Speed", .input = true } ]] [[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_Speed{ this };
	[[= ks::reflect::Key{ .name = "StartSize" } ]] [[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_StartSize{ this };
	[[= ks::reflect::Key{ .name = "EndSize" } ]] [[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_EndSize{ this };
	[[= ks::reflect::Key{ .name = "Rate", .input = true } ]] [[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_Rate{ this };
	[[= ks::reflect::Key{ .name = "JetLength", .input = true } ]] [[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_JetLength{ this };	// Length of the jet. Lifetime is derived from this.
	[[= ks::reflect::Key{ .name = "Roll" } ]] [[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flRollSpeed{ this };

	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_bEmit{ this };		// Emit particles?
	[[= ks::reflect::Key{ .name = "BaseSpread" } ]] [[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flBaseSpread{ this };
	
	CSmokeStackLightInfo		m_AmbientLight;
	CSmokeStackLightInfo		m_DirLight;

	[[= ks::reflect::Key{ .name = "Twist" } ]] [[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flTwist{ this };
	
	string_t		m_strMaterialModel;
	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<SendProxy_IntAddOne, ks::reflect::WireSide::Send>{} ]] ks::net::var< int > m_iMaterialModel{ this };

	[[= ks::reflect::Key{ .name = "WindAngle" } ]] int				m_WindAngle;
	[[= ks::reflect::Key{ .name = "WindSpeed" } ]] int				m_WindSpeed;
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::vec< Vector > m_vWind{ this };		// m_vWind is just calculated from m_WindAngle and m_WindSpeed.

	[[= ks::reflect::Key{ .name = "InitialState" } ]] bool			m_InitialState;
};

class CSprite : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CSprite > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_Sprite" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CSprite, CBaseEntity );
public:
	DECLARE_PREDICTABLE();
	DECLARE_NETWORKCLASS();

	CSprite();
	~CSprite();

	 void SetModel_Impl( const char *szModelName );

	void Spawn_Impl( void );
	void Precache_Impl( void );
	 void ComputeWorldSpaceSurroundingBox_Impl( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	void SetGlowProxySize( float flSize ) { m_flGlowProxySize = flSize; }

	 int ShouldTransmit_Impl( const CCheckTransmitInfo *pInfo );
	 int UpdateTransmitState_Impl( void );
	
	void SetAsTemporary( void ) { AddSpawnFlags( SF_SPRITE_TEMPORARY ); }
	bool IsTemporary( void ) { return ( HasSpawnFlags( SF_SPRITE_TEMPORARY ) ); }
	
	int	ObjectCaps_Impl( void );

	void OnRestore_Impl();

	void AnimateThink( void );
	void ExpandThink( void );
	void Animate( float frames );
	void Expand( float scaleSpeed, float fadeSpeed );
	void SpriteInit( const char *pSpriteName, const Vector &origin );

	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	// Input handlers
	[[= ks::reflect::Input{ .name = "HideSprite", .type = FIELD_VOID } ]] void InputHideSprite( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ShowSprite", .type = FIELD_VOID } ]] void InputShowSprite( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ToggleSprite", .type = FIELD_VOID } ]] void InputToggleSprite( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ColorRedValue", .type = FIELD_FLOAT } ]] void InputColorRedValue( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ColorBlueValue", .type = FIELD_FLOAT } ]] void InputColorBlueValue( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ColorGreenValue", .type = FIELD_FLOAT } ]] void InputColorGreenValue( inputdata_t &inputdata );

	inline void SetAttachment( CBaseEntity *pEntity, int attachment )
	{
		if ( pEntity )
		{
			m_hAttachedToEntity = pEntity;
			m_nAttachment = attachment;
			FollowEntity( pEntity );
		}
	}

	void TurnOff( void );
	void TurnOn( void );
	bool IsOn() { return !IsEffectActive( EF_NODRAW ); }

	inline float Frames( void ) { return m_flMaxFrame; }
	inline void SetTransparency( int rendermode, int r, int g, int b, int a, int fx )
	{
		SetRenderMode( (RenderMode_t)rendermode );
		SetColor( r, g, b );
		SetBrightness( a );
		SetRenderFX( (RenderFx_t)fx );
	}
	inline void SetTexture( int spriteIndex ) { SetModelIndex( spriteIndex ); }
	inline void SetColor( int r, int g, int b ) { SetRenderColor( r, g, b ); }
	
	void SetBrightness( int brightness, float duration = 0.0f );
	void SetScale( float scale, float duration = 0.0f );
	void SetSpriteScale( float scale );
	void EnableWorldSpaceScale( bool bEnable );

	float GetScale( void ) { return m_flSpriteScale; }
	int	GetBrightness( void ) { return m_nBrightness; }
	float GetHDRColorScale( void ) { return m_flHDRColorScale; }

	inline void FadeAndDie( float duration ) 
	{ 
		SetBrightness( 0, duration );
		SetThink(&CSprite::AnimateUntilDead); 
		m_flDieTime = gpGlobals->curtime + duration; 
		SetNextThink( gpGlobals->curtime );  
	}

	inline void AnimateAndDie( float framerate ) 
	{ 
		SetThink(&CSprite::AnimateUntilDead); 
		m_flSpriteFramerate = framerate;
		m_flDieTime = gpGlobals->curtime + (m_flMaxFrame / m_flSpriteFramerate); 
		SetNextThink( gpGlobals->curtime ); 
	}

	inline void AnimateForTime( float framerate, float time ) 
	{ 
		SetThink(&CSprite::AnimateUntilDead); 
		m_flSpriteFramerate = framerate;
		m_flDieTime = gpGlobals->curtime + time;
		SetNextThink( gpGlobals->curtime ); 
	}

	// FIXME: This completely blows.
	// Surely there's gotta be a better way.
	void FadeOutFromSpawn( )
	{
		SetThink(&CSprite::BeginFadeOutThink); 
		SetNextThink( gpGlobals->curtime + 0.01f ); 
	}

	void BeginFadeOutThink( )
	{
		FadeAndDie( 0.25f ); 
	}

	void AnimateUntilDead( void );
	DECLARE_DATADESC();

	static CSprite *SpriteCreate( const char *pSpriteName, const Vector &origin, bool animate );
	static CSprite *SpriteCreatePredictable( const char *module, int line, const char *pSpriteName, const Vector &origin, bool animate );

public:
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::handle< CBaseEntity > m_hAttachedToEntity{ this };
	[[= ks::reflect::Net{ .bits = 8 } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_nAttachment{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = 0, .high = 60.0f, .flags = SPROP_ROUNDUP } ]] [[= ks::reflect::Key{ .name = "framerate" } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_flSpriteFramerate{ this };
	[[= ks::reflect::Net{ .bits = 20, .low = 0.0f, .high = 256.0f, .flags = SPROP_ROUNDDOWN } ]] [[= ks::reflect::Key{ .name = "frame" } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_flFrame{ this };

	float		m_flDieTime;

private:

	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_nBrightness{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_flBrightnessTime{ this };
	
	[[= ks::reflect::Net{ .bits = 8, .low = 0.0f, .high = MAX_SPRITE_SCALE, .flags = SPROP_ROUNDUP } ]] [[= ks::reflect::Proxy<RecvProxy_SpriteScale, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Key{ .name = "scale" } ]] [[= ks::reflect::Key{ .name = "SetScale", .input = true } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_flSpriteScale{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_flScaleTime{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bWorldSpaceScale{ this };
	[[= ks::reflect::Net{ .bits = 6, .low = 0.0f, .high = MAX_GLOW_PROXY_SIZE, .flags = SPROP_ROUNDUP } ]] [[= ks::reflect::Key{ .name = "GlowProxySize" } ]] ks::net::var< float > m_flGlowProxySize{ this };
	[[= ks::reflect::Net{ .bits = 0, .low = 0.0f, .high = 100.0f, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "HDRColorScale" } ]] ks::net::var< float > m_flHDRColorScale{ this };

	float		m_flLastTime;
	float		m_flMaxFrame;

	float		m_flStartScale;
	float		m_flDestScale;		//Destination scale
	float		m_flScaleTimeStart;	//Real time for start of scale
	int			m_nStartBrightness;
	int			m_nDestBrightness;		//Destination brightness
	float		m_flBrightnessTimeStart;//Real time for brightness

};

class CSpriteOriented : public CSprite
{
	[[no_unique_address]] ks::kind_stamp< CSpriteOriented > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_SpriteOriented" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CSpriteOriented, CSprite );
	DECLARE_SERVERCLASS();
	void Spawn_Impl( void );
};

// Macro to wrap creation
template <typename T1, typename T2, typename T3>
inline auto SPRITE_CREATE_PREDICTABLE( T1 name, T2 origin, T3 animate, std::source_location loc = std::source_location::current() )
{
	return CSprite::SpriteCreatePredictable( loc.file_name(), static_cast<int>( loc.line() ), name, origin, animate );
}




//-----------------------------------------------------------------------------
// Sprite trail
//-----------------------------------------------------------------------------
struct TrailPoint_t
{
	DECLARE_SIMPLE_DATADESC();

	Vector	m_vecScreenPos;
	float	m_flDieTime;
	float	m_flTexCoord;
	float	m_flWidthVariance;
};

class CSpriteTrail : public CSprite
{
	[[no_unique_address]] ks::kind_stamp< CSpriteTrail > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CSpriteTrail();
private:
	[[= ks::reflect::NetTable{ .name = "DT_SpriteTrail" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CSpriteTrail, CSprite );
	DECLARE_DATADESC();
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

public:
	CSpriteTrail( void );

	// Sets parameters of the sprite trail
	void SetLifeTime( float time );
	void SetStartWidth( float flStartWidth );
	void SetEndWidth( float flEndWidth );
	void SetStartWidthVariance( float flStartWidthVariance );
	void SetTextureResolution( float flTexelsPerInch );
	void SetMinFadeLength( float flMinFadeLength );
	void SetSkybox( const Vector &vecSkyboxOrigin, float flSkyboxScale );

	// Is the trail in the skybox?
	bool IsInSkybox() const;
	void Spawn_Impl( void );
	void Precache_Impl( void );

	// Server only code
	static CSpriteTrail *SpriteTrailCreate( const char *pSpriteName, const Vector &origin, bool animate );

private:

	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "lifetime" } ]] ks::net::var< float > m_flLifeTime{ this };	// Amount of time before a new trail segment fades away
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "startwidth" } ]] ks::net::var< float > m_flStartWidth{ this };	// The starting scale
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "endwidth" } ]] ks::net::var< float > m_flEndWidth{ this };	// The ending scale
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flStartWidthVariance{ this };	// The starting scale
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flTextureRes{ this };	// Texture resolution along the trail
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flMinFadeLength{ this };	// The end of the trail must fade out for this many units
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecSkyboxOrigin{ this };	// What's our skybox origin?
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flSkyboxScale{ this };	// What's our skybox scale?

	[[= ks::reflect::Key{ .name = "spritename" } ]] string_t m_iszSpriteName;
	[[= ks::reflect::Key{ .name = "animate" } ]] bool	m_bAnimate;
};

class CSteamJet;





// Purpose: Defines the server side of a steam jet particle system entity.

//NOTENOTE: Mirrored in cl_dlls\c_steamjet.cpp
inline constexpr auto STEAM_NORMAL = 0;

inline constexpr auto STEAM_HEATWAVE = 1;

//==================================================
// CSteamJet
//==================================================

class CSteamJet : public CBaseParticleEntity
{
	[[no_unique_address]] ks::kind_stamp< CSteamJet > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CSteamJet();
private:
	[[= ks::reflect::NetTable{ .name = "DT_SteamJet" } ]]
	[[= ks::reflect::From<"m_spawnflags", ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED }>{} ]]
	static constexpr bool ks_class = true;

public:
	CSteamJet();
	DECLARE_CLASS( CSteamJet, CBaseParticleEntity );
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	void	Spawn_Impl( void );
	void	Precache_Impl( void );

protected:

	// Input handlers.
	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void InputTurnOn(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void InputTurnOff(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle(inputdata_t &data);

// Stuff from the datatable.
public:
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "SpreadSpeed", .input = true } ]] ks::net::var< float > m_SpreadSpeed{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "Speed", .input = true } ]] ks::net::var< float > m_Speed{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "StartSize" } ]] ks::net::var< float > m_StartSize{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "EndSize" } ]] ks::net::var< float > m_EndSize{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "Rate", .input = true } ]] ks::net::var< float > m_Rate{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "JetLength", .input = true } ]] ks::net::var< float > m_JetLength{ this };	// Length of the jet. Lifetime is derived from this.

	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_bEmit{ this };		// Emit particles?
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bFaceLeft{ this };	// For support of legacy env_steamjet, which faced left instead of forward.
	[[= ks::reflect::Key{ .name = "InitialState" } ]] bool			m_InitialState;

	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "Type" } ]] ks::net::var< int > m_nType{ this };		// Type of steam (normal, heatwave)
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "RollSpeed" } ]] ks::net::var< float > m_flRollSpeed{ this };

	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
};



// Used to initialize m_flBaseDamage to something that we know pretty much for sure
// hasn't been modified by a user. 
inline constexpr auto BASEDAMAGE_NOT_SPECIFIED = std::numeric_limits<float>::max();

class ParticleSmokeGrenade : public CBaseParticleEntity
{
	[[no_unique_address]] ks::kind_stamp< ParticleSmokeGrenade > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_ParticleSmokeGrenade" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( ParticleSmokeGrenade, CBaseParticleEntity );
	DECLARE_SERVERCLASS();

						ParticleSmokeGrenade();
	
	~ParticleSmokeGrenade();

	void		Spawn_Impl( void );
	int			UpdateTransmitState_Impl( void );
	void				SetCreator(CBasePlayer *creator);
	CBasePlayer*		GetCreator();

public:

	// Tell the client entity to start filling the volume.
	void				FillVolume();

	// Set the times it fades out at.
	void				SetFadeTime(float startTime, float endTime);

	// Set time to fade out relative to current time
	void				SetRelativeFadeTime(float startTime, float endTime);

	// Set the tint color of the grenade smoke.
	void				SetSmokeColor(Vector color);

	void				Think_Impl( void );

public:
	
	// Stage 0 (default): make a smoke trail that follows the entity it's following.
	// Stage 1          : fill a volume with smoke.
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< unsigned char > m_CurrentStage{ this };

	[[= ks::reflect::Net{} ]] ks::net::var< float > m_flSpawnTime{ this };

	// When to fade in and out.
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_FadeStartTime{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_FadeEndTime{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::var< Vector > m_MinColor{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::var< Vector > m_MaxColor{ this };

protected:
    
	EHANDLE m_creatorPlayer;
};






//-----------------------------------------------------------------------------
// Purpose: An entity that spawns and controls a particle system
//-----------------------------------------------------------------------------
class CParticleSystem : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CParticleSystem > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CParticleSystem();
private:
	[[= ks::reflect::NetTable{ .name = "DT_ParticleSystem", .base = false } ]]
	[[= ks::reflect::From<"m_vecOrigin", ks::reflect::Net{ .bits = -1, .low = 0.0f, .high = kHighDefault, .flags = SPROP_COORD|SPROP_CHANGES_OFTEN, .enc = ks::reflect::WireEnc::Vector }, SendProxy_Origin>{} ]]
	[[= ks::reflect::From<"m_fEffects", ks::reflect::Net{ .bits = EF_MAX_BITS, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_hOwnerEntity", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_hMoveParent", ks::reflect::Net{ .wire = "moveparent" }>{} ]]
	[[= ks::reflect::From<"m_iParentAttachment", ks::reflect::Net{ .bits = NUM_PARENTATTACHMENT_BITS, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_angRotation", ks::reflect::Net{ .bits = 13, .flags = SPROP_CHANGES_OFTEN, .enc = ks::reflect::WireEnc::QAngles }, SendProxy_Angles>{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CParticleSystem, CBaseEntity );
public:
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CParticleSystem( void );

	void Precache_Impl( void );
	void Spawn_Impl( void );
	void Activate_Impl( void );
	int  UpdateTransmitState_Impl(void);
	int	 ObjectCaps_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	bool GetKeyValue_Impl( const char *szKeyName, char *szValue, int iMaxLen );

	void		StartParticleSystem( void );
	void		StopParticleSystem( int nStopType = STOP_NORMAL );

	[[= ks::reflect::Input{ .name = "Start", .type = FIELD_VOID } ]] void		InputStart( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Stop", .type = FIELD_VOID } ]] void		InputStop( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StopPlayEndCap", .type = FIELD_VOID } ]] void		InputStopEndCap( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "DestroyImmediately", .type = FIELD_VOID } ]] void		InputDestroy( inputdata_t &inputdata );
	void		StartParticleSystemThink( void );
	bool		SetControlPointValue( int iControlPoint, const Vector &vValue ); //server controlled control points (variables in particle effects instead of literal follow points)
	void		DisableSaveRestore( bool bState ) { m_bNoSave = bState; }

	enum
	{	
		kSERVERCONTROLLEDPOINTS = 4,
		kMAXCONTROLPOINTS = 63, ///< actually one less than the total number of cpoints since 0 is assumed to be me
	}; 
	
	// stop types
	enum 
	{
		STOP_NORMAL = 0,
		STOP_DESTROY_IMMEDIATELY,
		STOP_PLAY_ENDCAP,
		NUM_STOP_TYPES
	};

protected:

	/// Load up and resolve the entities that are supposed to be the control points 
	void ReadControlPointEnts( void );

	bool				m_bNoSave;
	[[= ks::reflect::Key{ .name = "start_active" } ]] bool				m_bStartActive;
	[[= ks::reflect::Key{ .name = "effect_name" } ]] string_t			m_iszEffectName;
	[[= ks::reflect::Net{} ]] ks::net::string< MAX_PATH > m_szSnapshotFileName{ this };
	
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bActive{ this };
	// bits: Q_log2( NUM_STOP_TYPES ) + 1, spelled out because Q_log2 is a runtime call.
	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nStopType{ this };
	[[= ks::reflect::Net{ .bits = MAX_PARTICLESYSTEMS_STRING_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iEffectIndex{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flStartTime{ this };	// Time at which this effect was started.  This is used after restoring an active effect.
	
	//server controlled control points (variables in particle effects instead of literal follow points)
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_NOSCALE } ]] ks::net::array< Vector, kSERVERCONTROLLEDPOINTS > m_vServerControlPoints{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_UNSIGNED } ]] ks::net::array< uint8, kSERVERCONTROLLEDPOINTS > m_iServerControlPointAssignments{ this };

	[[= ks::reflect::Key{ .name = "cpoint63", .index = 62 } ]] [[= ks::reflect::Key{ .name = "cpoint62", .index = 61 } ]] [[= ks::reflect::Key{ .name = "cpoint61", .index = 60 } ]] [[= ks::reflect::Key{ .name = "cpoint60", .index = 59 } ]] [[= ks::reflect::Key{ .name = "cpoint59", .index = 58 } ]] [[= ks::reflect::Key{ .name = "cpoint58", .index = 57 } ]] [[= ks::reflect::Key{ .name = "cpoint57", .index = 56 } ]] [[= ks::reflect::Key{ .name = "cpoint56", .index = 55 } ]] [[= ks::reflect::Key{ .name = "cpoint55", .index = 54 } ]] [[= ks::reflect::Key{ .name = "cpoint54", .index = 53 } ]] [[= ks::reflect::Key{ .name = "cpoint53", .index = 52 } ]] [[= ks::reflect::Key{ .name = "cpoint52", .index = 51 } ]] [[= ks::reflect::Key{ .name = "cpoint51", .index = 50 } ]] [[= ks::reflect::Key{ .name = "cpoint50", .index = 49 } ]] [[= ks::reflect::Key{ .name = "cpoint49", .index = 48 } ]] [[= ks::reflect::Key{ .name = "cpoint48", .index = 47 } ]] [[= ks::reflect::Key{ .name = "cpoint47", .index = 46 } ]] [[= ks::reflect::Key{ .name = "cpoint46", .index = 45 } ]] [[= ks::reflect::Key{ .name = "cpoint45", .index = 44 } ]] [[= ks::reflect::Key{ .name = "cpoint44", .index = 43 } ]] [[= ks::reflect::Key{ .name = "cpoint43", .index = 42 } ]] [[= ks::reflect::Key{ .name = "cpoint42", .index = 41 } ]] [[= ks::reflect::Key{ .name = "cpoint41", .index = 40 } ]] [[= ks::reflect::Key{ .name = "cpoint40", .index = 39 } ]] [[= ks::reflect::Key{ .name = "cpoint39", .index = 38 } ]] [[= ks::reflect::Key{ .name = "cpoint38", .index = 37 } ]] [[= ks::reflect::Key{ .name = "cpoint37", .index = 36 } ]] [[= ks::reflect::Key{ .name = "cpoint36", .index = 35 } ]] [[= ks::reflect::Key{ .name = "cpoint35", .index = 34 } ]] [[= ks::reflect::Key{ .name = "cpoint34", .index = 33 } ]] [[= ks::reflect::Key{ .name = "cpoint33", .index = 32 } ]] [[= ks::reflect::Key{ .name = "cpoint32", .index = 31 } ]] [[= ks::reflect::Key{ .name = "cpoint31", .index = 30 } ]] [[= ks::reflect::Key{ .name = "cpoint30", .index = 29 } ]] [[= ks::reflect::Key{ .name = "cpoint29", .index = 28 } ]] [[= ks::reflect::Key{ .name = "cpoint28", .index = 27 } ]] [[= ks::reflect::Key{ .name = "cpoint27", .index = 26 } ]] [[= ks::reflect::Key{ .name = "cpoint26", .index = 25 } ]] [[= ks::reflect::Key{ .name = "cpoint25", .index = 24 } ]] [[= ks::reflect::Key{ .name = "cpoint24", .index = 23 } ]] [[= ks::reflect::Key{ .name = "cpoint23", .index = 22 } ]] [[= ks::reflect::Key{ .name = "cpoint22", .index = 21 } ]] [[= ks::reflect::Key{ .name = "cpoint21", .index = 20 } ]] [[= ks::reflect::Key{ .name = "cpoint20", .index = 19 } ]] [[= ks::reflect::Key{ .name = "cpoint19", .index = 18 } ]] [[= ks::reflect::Key{ .name = "cpoint18", .index = 17 } ]] [[= ks::reflect::Key{ .name = "cpoint17", .index = 16 } ]] [[= ks::reflect::Key{ .name = "cpoint16", .index = 15 } ]] [[= ks::reflect::Key{ .name = "cpoint15", .index = 14 } ]] [[= ks::reflect::Key{ .name = "cpoint14", .index = 13 } ]] [[= ks::reflect::Key{ .name = "cpoint13", .index = 12 } ]] [[= ks::reflect::Key{ .name = "cpoint12", .index = 11 } ]] [[= ks::reflect::Key{ .name = "cpoint11", .index = 10 } ]] [[= ks::reflect::Key{ .name = "cpoint10", .index = 9 } ]] [[= ks::reflect::Key{ .name = "cpoint9", .index = 8 } ]] [[= ks::reflect::Key{ .name = "cpoint8", .index = 7 } ]] [[= ks::reflect::Key{ .name = "cpoint7", .index = 6 } ]] [[= ks::reflect::Key{ .name = "cpoint6", .index = 5 } ]] [[= ks::reflect::Key{ .name = "cpoint5", .index = 4 } ]] [[= ks::reflect::Key{ .name = "cpoint4", .index = 3 } ]] [[= ks::reflect::Key{ .name = "cpoint3", .index = 2 } ]] [[= ks::reflect::Key{ .name = "cpoint2", .index = 1 } ]] [[= ks::reflect::Key{ .name = "cpoint1", .index = 0 } ]] string_t			m_iszControlPointNames[kMAXCONTROLPOINTS];
	[[= ks::reflect::Net{} ]] ks::net::array< EHANDLE, kMAXCONTROLPOINTS > m_hControlPointEnts{ this };
	[[= ks::reflect::Net{ .bits = 3, .flags = SPROP_UNSIGNED } ]]
	               [[= ks::reflect::Key{ .name = "cpoint1_parent", .index = 0 } ]] [[= ks::reflect::Key{ .name = "cpoint2_parent", .index = 1 } ]] [[= ks::reflect::Key{ .name = "cpoint3_parent", .index = 2 } ]] [[= ks::reflect::Key{ .name = "cpoint4_parent", .index = 3 } ]] [[= ks::reflect::Key{ .name = "cpoint5_parent", .index = 4 } ]] [[= ks::reflect::Key{ .name = "cpoint6_parent", .index = 5 } ]] [[= ks::reflect::Key{ .name = "cpoint7_parent", .index = 6 } ]] ks::net::array< unsigned char, kMAXCONTROLPOINTS > m_iControlPointParents{ this };
};




//-----------------------------------------------------------------------------
// Spawnflag for CPathTrack
//-----------------------------------------------------------------------------
inline constexpr auto SF_PATH_DISABLED = 0x00000001;

//#define SF_PATH_FIREONCE		0x00000002
inline constexpr auto SF_PATH_ALTREVERSE = 0x00000004;

inline constexpr auto SF_PATH_DISABLE_TRAIN = 0x00000008;

inline constexpr auto SF_PATH_TELEPORT = 0x00000010;

inline constexpr auto SF_PATH_ALTERNATE = 0x00008000;

class CTesla : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CTesla > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CTesla();
private:
	[[= ks::reflect::NetTable{ .name = "DT_Tesla" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTesla, CBaseEntity );
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	CTesla();

	void Spawn_Impl();
	void Activate_Impl();
	void Precache_Impl();

	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void InputTurnOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void InputTurnOff( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "DoSpark", .type = FIELD_VOID } ]] void InputDoSpark( inputdata_t &inputdata );

	void DoSpark();
	void ShootArcThink();
	
	void SetupForNextArc();
	CBaseEntity* GetSourceEntity();

public:
	
	// Tesla parameters.
	[[= ks::reflect::Key{ .name = "m_SourceEntityName" } ]] string_t m_SourceEntityName;	// Which entity the arcs come from.
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "m_SoundName" } ]] ks::net::var< string_t > m_SoundName{ this };			// What sound to play when arcing.

	[[= ks::reflect::Key{ .name = "m_Color" } ]] color32 m_Color;
	[[= ks::reflect::Key{ .name = "beamcount_max", .index = 1 } ]] [[= ks::reflect::Key{ .name = "beamcount_min", .index = 0 } ]] int m_NumBeams[2];		// Number of beams per spark.
	
	[[= ks::reflect::Key{ .name = "m_flRadius" } ]] float m_flRadius;		// Radius it looks for surfaces to arc to.
	
	[[= ks::reflect::Key{ .name = "thick_max", .index = 1 } ]] [[= ks::reflect::Key{ .name = "thick_min", .index = 0 } ]] float m_flThickness[2];		// Beam thickness.
	[[= ks::reflect::Key{ .name = "lifetime_max", .index = 1 } ]] [[= ks::reflect::Key{ .name = "lifetime_min", .index = 0 } ]] float m_flTimeVisible[2];	// How long each beam stays around (min/max).
	[[= ks::reflect::Key{ .name = "interval_max", .index = 1 } ]] [[= ks::reflect::Key{ .name = "interval_min", .index = 0 } ]] float m_flArcInterval[2];	// Time between args (min/max).

	[[= ks::reflect::Key{ .name = "m_bOn" } ]] bool m_bOn;

	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "texture" } ]] ks::net::var< string_t > m_iszSpriteName{ this };
};



class CParticleFire : public CBaseParticleEntity
{
	[[no_unique_address]] ks::kind_stamp< CParticleFire > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CParticleFire();
private:
	[[= ks::reflect::NetTable{ .name = "DT_ParticleFire", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	CParticleFire();

	DECLARE_CLASS( CParticleFire, CBaseParticleEntity );

					DECLARE_SERVERCLASS();

	// The client shoots a ray out and starts creating fire where it hits.
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vOrigin{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vDirection{ this };
};



//==================================================
// CParticleLight. These are tied to 
//==================================================

inline constexpr const char *PARTICLELIGHT_ENTNAME = "env_particlelight";

class CParticleLight : public CServerOnlyPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CParticleLight > m_kindStamp{ this };
public:
	DECLARE_CLASS( CParticleLight, CServerOnlyPointEntity );
	DECLARE_DATADESC();

					CParticleLight();

public:
	[[= ks::reflect::Key{ .name = "Intensity" } ]] float			m_flIntensity;
	[[= ks::reflect::Key{ .name = "Color" } ]] Vector			m_vColor;	// 0-255
	[[= ks::reflect::Key{ .name = "PSName" } ]] string_t		m_PSName;	// Name of the particle system entity this light affects.
	[[= ks::reflect::Key{ .name = "Directional" } ]] bool			m_bDirectional;
};









class CPlasma : public CBaseFire
{
	[[no_unique_address]] ks::kind_stamp< CPlasma > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_Plasma" } ]]
	[[= ks::reflect::From<"m_flScale", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_flScaleTime", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_nFlags", ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED }>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CPlasma, CBaseFire );

	CPlasma( void );
	~CPlasma( void );
	void	EnableSmoke( int state );

	void	Precache_Impl( void );

	DECLARE_SERVERCLASS();

public:

	//Client-side
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nPlasmaModelIndex{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nPlasmaModelIndex2{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nGlowModelIndex{ this };

	//Server-side
};










class CRopeKeyframe : public CBaseEntity, public IPositionWatcher
{
	[[no_unique_address]] ks::kind_stamp< CRopeKeyframe > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_RopeKeyframe", .base = false } ]]
	[[= ks::reflect::From<"m_vecOrigin", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector }>{} ]]
	[[= ks::reflect::From<"m_hMoveParent", ks::reflect::Net{ .wire = "moveparent" }>{} ]]
	[[= ks::reflect::From<"m_iParentAttachment", ks::reflect::Net{ .bits = NUM_PARENTATTACHMENT_BITS, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_nMinCPULevel", ks::reflect::Net{ .bits = CPU_LEVEL_BIT_COUNT, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_nMaxCPULevel", ks::reflect::Net{ .bits = CPU_LEVEL_BIT_COUNT, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_nMinGPULevel", ks::reflect::Net{ .bits = GPU_LEVEL_BIT_COUNT, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_nMaxGPULevel", ks::reflect::Net{ .bits = GPU_LEVEL_BIT_COUNT, .flags = SPROP_UNSIGNED }>{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CRopeKeyframe, CBaseEntity );
public:
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

					CRopeKeyframe();
	~CRopeKeyframe();

	// Create a rope and attach it to two entities.
	// Attachment points on the entities are optional.
	static CRopeKeyframe* Create(
		CBaseEntity *pStartEnt,
		CBaseEntity *pEndEnt,
		int iStartAttachment=0,
		int iEndAttachment=0,
		int ropeWidth = 2,
		const char *pMaterialName = "cable/cable.vmt",		// Note: whoever creates the rope must
															// use PrecacheModel for whatever material
															// it specifies here.
		int numSegments = 5,
		const char *pClassName = "keyframe_rope"
		);

	static CRopeKeyframe* CreateWithSecondPointDetached(
		CBaseEntity *pStartEnt,
		int iStartAttachment = 0,	// must be 0 if you don't want to use a specific model attachment.
		int ropeLength = 20,
		int ropeWidth = 2,
		const char *pMaterialName = "cable/cable.vmt",		// Note: whoever creates the rope
															// use PrecacheModel for whatever material
															// it specifies here.
		int numSegments = 5,
		bool bInitialHang = false,
		const char *pClassName = "keyframe_rope"
		);

	bool		SetupHangDistance( float flHangDist );
	void		ActivateStartDirectionConstraints( bool bEnable );
	void		ActivateEndDirectionConstraints( bool bEnable );

	// Shakes all ropes near vCenter. The higher flMagnitude is, the larger the shake will be.
	static void ShakeRopes( const Vector &vCenter, float flRadius, float flMagnitude );
	static void PrecacheShakeRopes();

// CBaseEntity overrides.
public:
	
	// don't cross transitions
	int		ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION; }
	void	Activate_Impl();
	void	Precache_Impl();
	void	Spawn_Impl( void );
	int		OnTakeDamage_Impl( const CTakeDamageInfo &info );
	using BaseClass::KeyValue_Impl;
	bool	KeyValue_Impl( const char *szKeyName, const char *szValue );

	void			PropagateForce(CBaseEntity *pActivator, CBaseEntity *pCaller, CBaseEntity *pFirstLink, float x, float y, float z);

	// Once-off length recalculation
	void			RecalculateLength( void );

	// Kill myself when I next come to rest
	void			DieAtNextRest( void );

	int		UpdateTransmitState_Impl(void);
	void	SetTransmit_Impl( CCheckTransmitInfo *pInfo, bool bAlways );
	void	SetParent_Impl( CBaseEntity *pParentEntity, int iAttachment );

// Input functions.
public:

	[[= ks::reflect::Input{ .name = "SetScrollSpeed", .type = FIELD_FLOAT } ]] void InputSetScrollSpeed( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetForce", .type = FIELD_VECTOR } ]] void InputSetForce( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Break", .type = FIELD_VOID } ]] void InputBreak( inputdata_t &inputdata );

public:

	bool			Break( void );
	void			DetachPoint( int iPoint );
	
	void			EndpointsChanged();

	// By default, ropes don't collide with the world. Call this to enable it.
	void			EnableCollision();

	// Toggle wind.
	void			EnableWind( bool bEnable );

	CBaseEntity*	GetStartPoint() { return m_hStartPoint.Get(); }
	int				GetStartAttachment() { return m_iStartAttachment; };

	CBaseEntity*	GetEndPoint() { return m_hEndPoint.Get(); }
	int				GetEndAttachment() { return m_iEndAttachment; };

	void			SetStartPoint( CBaseEntity *pStartPoint, int attachment = 0 );
	void			SetEndPoint( CBaseEntity *pEndPoint, int attachment = 0 );

	// See ROPE_PLAYER_WPN_ATTACH for info.
	void			EnablePlayerWeaponAttach( bool bAttach );

	// IPositionWatcher
	void NotifyPositionChanged_Impl( CBaseEntity *pEntity );

private:
	// Unless this is called during initialization, the caller should have done
	// PrecacheModel on whatever material they specify in here.
	void			SetMaterial( const char *pName );

protected:
	void			SetAttachmentPoint( CBaseHandle &hOutEnt, short &iOutAttachment, CBaseEntity *pEnt, int iAttachment );

	// This is normally called by Activate but if you create the rope at runtime,
	// you must call it after you have setup its variables.
	public:
	void Init();
	void Init_Impl();
protected:

private:
	// These work just like the client-side versions.
	bool			GetEndPointPos2( CBaseEntity *pEnt, int iAttachment, Vector &v );
	bool			GetEndPointPos( int iPt, Vector &v );

	void			UpdateBBox( bool bForceRelink );

public:

	[[= ks::reflect::Net{ .bits = ROPE_NUMFLAGS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_RopeFlags{ this };		// Combination of ROPE_ defines in rope_shared.h
	
	[[= ks::reflect::Key{ .name = "NextKey" } ]] string_t	m_iNextLinkName;
	[[= ks::reflect::Net{ .bits = 13 } ]] [[= ks::reflect::Key{ .name = "Slack" } ]] ks::net::var< int > m_Slack{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "Width" } ]] ks::net::var< float > m_Width{ this };
	[[= ks::reflect::Net{ .bits = 10, .low = 0.1f, .high = 10.0f } ]] [[= ks::reflect::Key{ .name = "TextureScale" } ]] ks::net::var< float > m_TextureScale{ this };
	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nSegments{ this };		// Number of segments.
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bConstrainBetweenEndpoints{ this };

	string_t m_strRopeMaterialModel;
	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iRopeMaterialModelIndex{ this };	// Index of sprite model with the rope's material.
	
	// Number of subdivisions in between segments.
	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "Subdiv" } ]] ks::net::var< int > m_Subdiv{ this };
	
	// Used simply to wake up rope on the client side if it has gone to sleep
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< unsigned char > m_nChangeCount{ this };

	//EHANDLE		m_hNextLink;
	
	[[= ks::reflect::Net{ .bits = 15 } ]] ks::net::var< int > m_RopeLength{ this };	// Rope length at startup, used to calculate tension.

	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_fLockedPoints{ this };

	bool		m_bCreatedFromMapFile; // set to false when creating at runtime

	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "ScrollSpeed" } ]] ks::net::var< float > m_flScrollSpeed{ this };

	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iDefaultRopeMaterialModelIndex{ this };

private:
	// Used to detect changes.
	bool		m_bStartPointValid;
	bool		m_bEndPointValid;
	
	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_hStartPoint{ this };		// StartPoint/EndPoint are entities
	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_hEndPoint{ this };
	[[= ks::reflect::Net{ .bits = 5 } ]] ks::net::var< short > m_iStartAttachment{ this };	// StartAttachment/EndAttachment are attachment points.
	[[= ks::reflect::Net{ .bits = 5 } ]] ks::net::var< short > m_iEndAttachment{ this };
};




