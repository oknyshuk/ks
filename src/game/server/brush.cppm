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
#include "shareddefs.h"
#include "cmodel.h"
#include "bspfile.h"
#include "ispatialpartition.h"
#include "baseentity.h"
#include "filesystem.h"
#include "vcollide_parse.h"
#include "vphysics/object_hash.h"
#include "vphysics/constraints.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "const.h"
#include "rope_shared.h"
#include "videocfg/videocfg.h"
// headers the original (pre-split) context of these declarations included
#include <stddef.h>
#include "animation.h"
#include "gamestringpool.h"
#include "props_shared.h"
#include "bone_accessor.h"

// headers the original (pre-split) context of these declarations included
#include "tier2/tier2_logging.h"
#include "entity_mixins.h"
#include "activitylist.h"
#include "dt_recv.h"
#include "iclientunknown.h"
#include "iscenetokenprocessor.h"
#include "bittools.h"
#include "worldsize.h"
#include "engine/IEngineSound.h"
#include "engine/IStaticPropMgr.h"
#include "engine/ivdebugoverlay.h"
#include "ivoiceserver.h"
#include "proto_types.h"
#include "enginecallback.h"
#include "shake.h"
#include "util.h"
#include "ai_criteria.h"

#include "qlimits.h"
module ks.server:brush;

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
import ks.math.ssemath;
import std.compat;
import ks.core.color;
import ks.core.dbg;
import ks.tier1.memstack;
import ks.core.random;
import ks.tier1.exprevaluator;
import ks.tier1.generichash;
import ks.tier1.vector_ops;
import ks.tier1.strtools;
import ks.tier1.bitbuf;
import ks.tier1.icvar;
import ks.tier1.interfaces;
import ks.tier1.playerid;
import ks.tier1.registry;
import ks.math.pfns;
import ks.vstdlib.callqueue;
import :combat_character;
import :core_types;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :game_system;
import :props;

using namespace ::ks::reflect;

class CEffectData;

// Purpose: Arbitrary length bit string
//				** NOTE: This class does NOT override the bitwise operators
//						 as doing so would require overriding the operators
//						 to allocate memory for the returned bitstring.  This method
//						 would be prone to memory leaks as the calling party
//						 would have to remember to delete the memory.  Funtions
//						 are used instead to require the calling party to allocate
//						 and destroy their own memory


class CBaseButton : public CBaseToggle
{
	[[no_unique_address]] ks::kind_stamp< CBaseButton > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BaseButton" } ]]
	static constexpr bool ks_class = true;

public:

	DECLARE_CLASS( CBaseButton, CBaseToggle );
	DECLARE_SERVERCLASS();

	void Spawn_Impl( void );
	void Precache_Impl( void );
	bool CreateVPhysics_Impl();
	void RotSpawn( void );
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	int DrawDebugTextOverlays_Impl();

protected:

	void ButtonActivate( );
	void SparkSoundCache( void );

	void ButtonTouch( ::CBaseEntity *pOther );
	void ButtonSpark ( void );
	void TriggerAndWait( void );
	void ButtonReturn( void );
	void ButtonBackHome( void );
	void ButtonUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	bool OnUseLocked( CBaseEntity *pActivator );

	public:
	void Lock();
	void Lock_Impl();
protected:
	public:
	void Unlock();
	void Unlock_Impl();
protected:

	// Input handlers
	[[= ks::reflect::Input{ .name = "Lock", .type = FIELD_VOID } ]] void InputLock( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Unlock", .type = FIELD_VOID } ]] void InputUnlock( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Press", .type = FIELD_VOID } ]] void InputPress( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "PressIn", .type = FIELD_VOID } ]] void InputPressIn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "PressOut", .type = FIELD_VOID } ]] void InputPressOut( inputdata_t &inputdata );

	public: int OnTakeDamage_Impl( const CTakeDamageInfo &info );
	protected:
	
	enum BUTTON_CODE { BUTTON_NOTHING, BUTTON_ACTIVATE, BUTTON_RETURN, BUTTON_PRESS };

	BUTTON_CODE	ButtonResponseToTouch( void );
	void Press( CBaseEntity *pActivator, BUTTON_CODE eCode );
	
	DECLARE_DATADESC();

	public: int	ObjectCaps_Impl(void);
	protected:

	[[= ks::reflect::Key{ .name = "movedir" } ]] Vector m_vecMoveDir;

	bool	m_fStayPushed;		// button stays pushed in until touched again?
	bool	m_fRotating;		// a rotating button?  default is a sliding button.

	locksound_t m_ls;			// door lock sounds
	
	byte	m_bLockedSound;		// ordinals from entity selection
	byte	m_bLockedSentence;	
	byte	m_bUnlockedSound;	
	byte	m_bUnlockedSentence;
	bool	m_bLocked;
	[[= ks::reflect::Key{ .name = "sounds" } ]] int		m_sounds;
	float	m_flUseLockedTime;		// Controls how often we fire the OnUseLocked output.

	bool	m_bSolidBsp;

	string_t	m_sNoise;			// The actual WAV file name of the sound.

	[[= ks::reflect::Key{ .name = "OnDamaged" } ]] COutputEvent m_OnDamaged;
	[[= ks::reflect::Key{ .name = "OnPressed" } ]] COutputEvent m_OnPressed;
	[[= ks::reflect::Key{ .name = "OnUseLocked" } ]] COutputEvent m_OnUseLocked;
	[[= ks::reflect::Key{ .name = "OnIn" } ]] COutputEvent m_OnIn;
	[[= ks::reflect::Key{ .name = "OnOut" } ]] COutputEvent m_OnOut;

	int		m_nState;
};

//
// Rotating button (aka "lever")
//
class CRotButton : public CBaseButton
{
	[[no_unique_address]] ks::kind_stamp< CRotButton > m_kindStamp{ this };
public:
	DECLARE_CLASS( CRotButton, CBaseButton );

	void Spawn_Impl( void );
	bool CreateVPhysics_Impl( void );

};

class CMomentaryRotButton : public CRotButton
{
	[[no_unique_address]] ks::kind_stamp< CMomentaryRotButton > m_kindStamp{ this };
	[[= ks::reflect::KeyFrom<"m_bSolidBsp", ks::reflect::Key{ .name = "solidbsp" } >{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CMomentaryRotButton, CRotButton );

public:
	void	Spawn_Impl ( void );
	bool	CreateVPhysics_Impl( void );
	int	ObjectCaps_Impl( void );
	void	Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void	UseMoveDone( void );
	void	ReturnMoveDone( void );
	void	OutputMovementComplete(void);
	void	SetPositionMoveDone(void);
	void	UpdateSelf( float value, bool bPlaySound );

	void	PlaySound( void );
	void	UpdateTarget( float value, CBaseEntity *pActivator );

	int		DrawDebugTextOverlays_Impl(void);

	static CMomentaryRotButton *Instance( edict_t *pent ) { return (CMomentaryRotButton *)GetContainingEntity(pent); }

	float GetPos(const QAngle &vecAngles);

	DECLARE_DATADESC();

	void Lock_Impl();
	void Unlock_Impl();

	// Input handlers
	[[= ks::reflect::Input{ .name = "SetPosition", .type = FIELD_FLOAT } ]] void InputSetPosition( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetPositionImmediately", .type = FIELD_FLOAT } ]] void InputSetPositionImmediately( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "_DisableUpdateTarget", .type = FIELD_VOID } ]] void InputDisableUpdateTarget( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "_EnableUpdateTarget", .type = FIELD_VOID } ]] void InputEnableUpdateTarget( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );

	void Enable( void );
	void Enable_Impl( void );
	void Disable( void );
	void Disable_Impl( void );

	bool	m_bDisabled;

	[[= ks::reflect::Key{ .name = "Position" } ]] COutputFloat m_Position;
	[[= ks::reflect::Key{ .name = "OnUnpressed" } ]] COutputEvent m_OnUnpressed;
	[[= ks::reflect::Key{ .name = "OnFullyOpen" } ]] COutputEvent m_OnFullyOpen;
	[[= ks::reflect::Key{ .name = "OnFullyClosed" } ]] COutputEvent m_OnFullyClosed;
	[[= ks::reflect::Key{ .name = "OnReachedPosition" } ]] COutputEvent m_OnReachedPosition;

	int			m_lastUsed;
	QAngle		m_start;
	QAngle		m_end;
	float		m_IdealYaw;
	string_t	m_sNoise;

	bool		m_bUpdateTarget;		// Used when jiggling so that we don't jiggle the target (door, etc)

	[[= ks::reflect::Key{ .name = "StartDirection" } ]] int			m_direction;
	[[= ks::reflect::Key{ .name = "returnspeed" } ]] float		m_returnSpeed;
	[[= ks::reflect::Key{ .name = "StartPosition" } ]] float		m_flStartPosition;

protected:

	void UpdateThink( void );
};

//--------------------------------------------------------------------------------------------------------
//
//	CButtonTimed - func_button_timed
//
//--------------------------------------------------------------------------------------------------------






// Shared stuff between door portals and window portals.
class CFuncAreaPortalBase : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncAreaPortalBase > m_kindStamp{ this };
	DECLARE_CLASS( CFuncAreaPortalBase, CBaseEntity );
public:
	DECLARE_DATADESC();

					CFuncAreaPortalBase();
	~CFuncAreaPortalBase();

	// Areaportals must be placed in each map for preprocess, they can't use transitions
	int	ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION; }
	
	// This is called each frame for each client to all portals to close 
	// when the viewer is far enough away, or on the backside.
	//
	// The default implementation closes the portal if the viewer (plus some padding)
	// is on the backside of the portal. Return false if you close the portal.
	//
	// Returns whether or not the (server part of) the engine was told to shut the 
	// portal off for purposes of flowing through portals to determine which areas to
	// send to the client.
	//
	//
	// bIsOpenOnClient is usually the same as the return value but NOT always. Here's why (explained
	// here in depth because this case was discovered in a lengthy debugging session):
	//
	// - Each CFuncAreaPortalBase represents two dareaportal_t's (matched by CFuncAreaPortalBase::m_portalNumber
	//   and dareaportal_t::m_PortalKey). Each dareaportal_t leads into one of the connected areas
	//   and the dareaportal_t's have opposite-facing planes.
	//
	// - The engine's SetAreaPortalState function takes a portal key and closes BOTH dareaportal_t's associated with it.
	//
	// - UpdateVisibility may decide a portal leading out of the _area you're sitting in_ can be closed
	//   for purposes of flowing through areas because you're on the backside of the dareaportal_t that 
	//   you would flow out of. 
	//
	// - At the same time, you might be able to look through the other dareaportal_t attached to
	//   that portal key (right back into the area you're standing in). 
	//
	// - An illustration:
	//
	//	 --------------------
	//	 |					|
	//	 |	|--------|aaaaaa|
	//	 |	|		 |bbbbbb| <---- aaaa and bbbb area both for PortalKey1
	//	 |**|   	 |     	|
	//	 |	|		 | area	|
	//	 |**|		 |	2   |
	//	 |	|		 |------|
	//	 |	|		 |		|
	//	 |	---------- area |
	//	 |				1   |
	//	 |------------------|
	//
	// "aaaa" and "bbbb" each represent a different dareaportal_t, (aaa leads into area 2 and
	// bbb leads into area 1). They both represent the same portal key though (call it PortalKey1).
	//
	// When standing in area 1 (where the "area 1" text is), the engine will check aaaa and it'll notice
	// that you're on the wrong side of aaaa to be looking through it, so it'll say that PortalKey1 is closed
	// for purposes of flowing through areas on the server (it turns out you can get to area 2 through
	// the portal right above the "area 1" text).
	//
	// If you told the client that PortalKey1 was closed, then you'd get a pop when moving from area 1
	// to area 2 because the client would think you couldn't see through PortalKey1 into area 1 UNTIL
	// the server transmitted the new updated PortalKey bits, which can be lagged. 
	//
	// That's why we have bIsOpenOnClient which doesn't include this backfacing test.
	//
	// .. and they all lived happily ever after.
	// The End
	// 
	//
	//
	// Note: when you're standing in the space between the **'s, then the server would stop transmitting
	// the contents of area 2 because there would be no portal you were on the correct side of to
	// see into area 2.
	bool UpdateVisibility( const std::vector< Vector > &vecOrigins, float fovDistanceAdjustFactor, bool &bIsOpenOnClient );
	bool UpdateVisibility_Impl( const std::vector< Vector > &vecOrigins, float fovDistanceAdjustFactor, bool &bIsOpenOnClient );

public:

	// This matches two dareaportal_t::m_PortalKeys.	
	int				m_portalNumber;
	
	[[= ks::reflect::Key{ .name = "PortalVersion" } ]] int				m_iPortalVersion;

};

extern std::vector<CFuncAreaPortalBase*> g_AreaPortals;




class CFuncAreaPortalWindow : public CFuncAreaPortalBase
{
	[[no_unique_address]] ks::kind_stamp< CFuncAreaPortalWindow > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_FuncAreaPortalWindow" } ]]
	[[= ks::reflect::KeyFrom<"m_portalNumber", ks::reflect::Key{ .name = "portalnumber" } >{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFuncAreaPortalWindow, CFuncAreaPortalBase );	
	
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

					CFuncAreaPortalWindow();
					~CFuncAreaPortalWindow();

// Overrides.
public:

	void	Spawn_Impl();
	void	Activate_Impl();

// CFuncAreaPortalBase stuff.
public:

	bool	UpdateVisibility_Impl( const std::vector< Vector > &vecOrigins, float fovDistanceAdjustFactor, bool &bIsOpenOnClient );

public:
	// Returns false if the viewer is past the fadeout distance.
	bool IsWindowOpen( const std::vector< Vector > &vecOrigins, float fovDistanceAdjustFactor );

public:
	
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "FadeStartDist" } ]] ks::net::var< float > m_flFadeStartDist{ this };	// Distance at which it starts fading (when <= this, alpha=m_flTranslucencyLimit).
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "FadeDist" } ]] ks::net::var< float > m_flFadeDist{ this };		// Distance at which it becomes solid.

	// 0-1 value - minimum translucency it's allowed to get to.
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "TranslucencyLimit" } ]] ks::net::var< float > m_flTranslucencyLimit{ this };

	[[= ks::reflect::Key{ .name = "BackgroundBModel" } ]] string_t 		m_iBackgroundBModelName;	// string name of background bmodel
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_iBackgroundModelIndex{ this };

	//Input handlers
	[[= ks::reflect::Input{ .name = "SetFadeStartDistance", .type = FIELD_FLOAT } ]] void InputSetFadeStartDistance( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetFadeEndDistance", .type = FIELD_FLOAT } ]] void InputSetFadeEndDistance( inputdata_t &inputdata );
};








inline constexpr auto NUM_SHARDS = 6; // this many shards spawned when breakable objects break;

// Spawnflags for func breakable
inline constexpr auto SF_BREAK_TRIGGER_ONLY = 0x0001; // may only be broken by trigger

inline constexpr auto SF_BREAK_TOUCH = 0x0002; // can be 'crashed through' by running player (plate glass)

inline constexpr auto SF_BREAK_PRESSURE = 0x0004; // can be broken by a player standing on it

inline constexpr auto SF_BREAK_PHYSICS_BREAK_IMMEDIATELY = 0x0200; // the first physics collision this breakable has will immediately break it

inline constexpr auto SF_BREAK_DONT_TAKE_PHYSICS_DAMAGE = 0x0400; // this breakable doesn't take damage from physics collisions

inline constexpr auto SF_BREAK_NO_BULLET_PENETRATION = 0x0800; // don't allow bullets to penetrate

// Spawnflags for func_pushable (it's also func_breakable, so don't collide with those flags)
inline constexpr auto SF_PUSH_BREAKABLE = 0x0080;

inline constexpr auto SF_PUSH_NO_USE = 0x0100; // player cannot +use pickup this ent

class CInfoLadderDismount : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CInfoLadderDismount > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_InfoLadderDismount" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CInfoLadderDismount, CBaseEntity );
	DECLARE_NETWORKCLASS();

	 void DrawDebugGeometryOverlays_Impl();
};

typedef CHandle< CInfoLadderDismount > CInfoLadderDismountHandle;

// Spawnflags
inline constexpr auto SF_LADDER_DONTGETON = 1; // Set for ladders that are acting as automount points, but not really ladders

//-----------------------------------------------------------------------------
// Purpose: A player-climbable ladder
//-----------------------------------------------------------------------------
class CFuncLadder : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncLadder > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_FuncLadder" } ]]
	static constexpr bool ks_class = true;

public:

	DECLARE_CLASS( CFuncLadder, CBaseEntity );
	DECLARE_NETWORKCLASS();
	DECLARE_DATADESC();

	CFuncLadder();
	~CFuncLadder();

	 void Spawn_Impl();

	 void DrawDebugGeometryOverlays_Impl(void);

	int					GetDismountCount() const;
	CInfoLadderDismount	*GetDismount( int index );

	void	GetTopPosition( Vector& org );
	void	GetBottomPosition( Vector& org );
	void	ComputeLadderDir( Vector& bottomToTopVec );

	void	SetEndPoints( const Vector& p1, const Vector& p2 );

	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void	InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void	InputDisable( inputdata_t &inputdata );

	bool	IsEnabled() const;

	void	PlayerGotOn( CBasePlayer *pPlayer );
	void	PlayerGotOff( CBasePlayer *pPlayer );

	 void Activate_Impl();

	bool	DontGetOnLadder( void ) const;

	static int GetLadderCount();
	static CFuncLadder *GetLadder( int index );
	static std::vector< CFuncLadder * >	s_Ladders;
public:

	void FindNearbyDismountPoints( const Vector& origin, float radius, std::vector< CInfoLadderDismountHandle >& list );
	const char *GetSurfacePropName();

private:

	void	SearchForDismountPoints();

	// Movement vector from "bottom" to "top" of ladder
	[[= ks::reflect::Net{ .bits = SPROP_COORD, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecLadderDir{ this };

	// Dismount points near top/bottom of ladder, precomputed
	std::vector< CInfoLadderDismountHandle > m_Dismounts;

	// Endpoints for checking for mount/dismount
	[[= ks::reflect::Net{ .bits = SPROP_COORD, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] [[= ks::reflect::Key{ .name = "point0" } ]] ks::net::vec< Vector > m_vecPlayerMountPositionTop{ this };
	[[= ks::reflect::Net{ .bits = SPROP_COORD, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] [[= ks::reflect::Key{ .name = "point1" } ]] ks::net::vec< Vector > m_vecPlayerMountPositionBottom{ this };

	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool		m_bDisabled;
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bFakeLadder{ this };

	[[= ks::reflect::Key{ .name = "ladderSurfaceProperties" } ]] string_t	m_surfacePropName;
	//-----------------------------------------------------
	//	Outputs
	//-----------------------------------------------------
	[[= ks::reflect::Key{ .name = "OnPlayerGotOnLadder" } ]] COutputEvent	m_OnPlayerGotOnLadder;
	[[= ks::reflect::Key{ .name = "OnPlayerGotOffLadder" } ]] COutputEvent	m_OnPlayerGotOffLadder;

	public:  int UpdateTransmitState_Impl();
	private:
};

const char *FuncLadder_GetSurfaceprops(CBaseEntity *pLadderEntity);





class CFuncMoveLinear : public CBaseToggle
{
	[[no_unique_address]] ks::kind_stamp< CFuncMoveLinear > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CFuncMoveLinear();
	~CFuncMoveLinear();
private:
	[[= ks::reflect::NetTable{ .name = "DT_FuncMoveLinear" } ]]
	[[= ks::reflect::From<"m_vecVelocity", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector }>{} ]]
	[[= ks::reflect::From<"m_fFlags", ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED }>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFuncMoveLinear, CBaseToggle );
	DECLARE_SERVERCLASS();

	[[no_unique_address]] ks::net::sent_by_derived< "m_vecVelocity", "m_fFlags" > m_sentByDerived{ this };

	void		Spawn_Impl( void );
	void		Precache_Impl( void );
	bool		CreateVPhysics_Impl( void );
	bool		ShouldSavePhysics_Impl( void );

	void		MoveTo(Vector vPosition, float flSpeed);
	void		Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void		MoveDone_Impl( void );
	void		StopMoveSound( void );
	void		Blocked_Impl( CBaseEntity *pOther );
	void		SetPosition( float flPosition );

	int			DrawDebugTextOverlays_Impl(void);

	// Input handlers
	[[= ks::reflect::Input{ .name = "Open", .type = FIELD_VOID } ]] void InputOpen( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Close", .type = FIELD_VOID } ]] void InputClose( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetPosition", .type = FIELD_FLOAT } ]] void InputSetPosition( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetSpeed", .type = FIELD_FLOAT } ]] void InputSetSpeed( inputdata_t &inputdata );
	
	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "movedir" } ]] Vector		m_vecMoveDir;			// Move direction.

	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "StartSound" } ]] string_t	m_soundStart;			// start and looping sound
	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "StopSound" } ]] string_t	m_soundStop;			// stop sound
	string_t	m_currentSound;			// sound I'm playing

	[[= ks::reflect::Key{ .name = "BlockDamage" } ]] float		m_flBlockDamage;		// Damage inflicted when blocked.
	[[= ks::reflect::Key{ .name = "StartPosition" } ]] float		m_flStartPosition;		// Position of brush when spawned
	[[= ks::reflect::Key{ .name = "MoveDistance" } ]] float		m_flMoveDistance;		// Total distance the brush can move

	IPhysicsFluidController *m_pFluidController;

	// Outputs
	[[= ks::reflect::Key{ .name = "OnFullyOpen" } ]] COutputEvent m_OnFullyOpen;
	[[= ks::reflect::Key{ .name = "OnFullyClosed" } ]] COutputEvent m_OnFullyClosed;
};










// Debug history should be disabled in release builds
//#define DISABLE_DEBUG_HISTORY

//#include "items.h"

extern ConVar sk_autoaim_mode;

// weapon respawning return codes
enum
{	
	GR_NONE = 0,
	
	GR_WEAPON_RESPAWN_YES,
	GR_WEAPON_RESPAWN_NO,
	
	GR_AMMO_RESPAWN_YES,
	GR_AMMO_RESPAWN_NO,
	
	GR_ITEM_RESPAWN_YES,
	GR_ITEM_RESPAWN_NO,

	GR_PLR_DROP_GUN_ALL,
	GR_PLR_DROP_GUN_ACTIVE,
	GR_PLR_DROP_GUN_NO,

	GR_PLR_DROP_AMMO_ALL,
	GR_PLR_DROP_AMMO_ACTIVE,
	GR_PLR_DROP_AMMO_NO,
};

// Player relationship return codes
enum
{
	GR_NOTTEAMMATE = 0,
	GR_TEAMMATE,
	GR_ENEMY,
	GR_ALLY,
	GR_NEUTRAL,
};

//-----------------------------------------------------------------------------
// Purpose: basic solid geometry
// enabled state:	brush is visible
// disabled staute:	brush not visible
//-----------------------------------------------------------------------------
class CFuncBrush : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncBrush > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_FuncBrush" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFuncBrush, CBaseEntity );

	void Spawn_Impl( void );
	void Activate_Impl( void );
	bool CreateVPhysics_Impl( void );

	int	ObjectCaps_Impl( void ) { return HasSpawnFlags(SF_IGNORE_PLAYERUSE) ? BaseClass::ObjectCaps_Impl() : BaseClass::ObjectCaps_Impl() | FCAP_IMPULSE_USE; }

	int DrawDebugTextOverlays_Impl( void );

	void TurnOff( void );
	void TurnOn( void );

	// Input handlers
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputTurnOff( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputTurnOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetExcluded", .type = FIELD_STRING } ]] void InputSetExcluded( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetInvert", .type = FIELD_BOOLEAN } ]] void InputSetInvert( inputdata_t &inputdata );

	enum BrushSolidities_e {
		BRUSHSOLID_TOGGLE = 0,
		BRUSHSOLID_NEVER  = 1,
		BRUSHSOLID_ALWAYS = 2,
	};

	[[= ks::reflect::Key{ .name = "Solidity" } ]] BrushSolidities_e m_iSolidity;
	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] int m_iDisabled;
	[[= ks::reflect::Key{ .name = "excludednpc" } ]] string_t m_iszExcludedClass;
	[[= ks::reflect::Key{ .name = "solidbsp" } ]] bool m_bSolidBsp;
	[[= ks::reflect::Key{ .name = "invert_exclusion" } ]] bool m_bInvertExclusion;

	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	bool IsOn( void );
};

inline constexpr auto MODELSOUNDSCACHE_VERSION = 5;

//--------------------------------------------------------------------------------------------------------
struct FloorInfo
{
	float height;		// Height of this floor
	string_t name;		// Name of this floor
	EHANDLE button;		// Button that moves the elevator to this floor
};

//--------------------------------------------------------------------------------------------------------

	EXTERN_SEND_TABLE( DT_EffectData );

inline constexpr auto EFFECTDATA_SERVER_IGNOREPREDICTIONCULL = 0x4;

// NOTE: These flags are specifically *not* networked; so it's placed above the max effect flag bits
inline constexpr auto EFFECTDATA_NO_RECORD = 0x80000000;

inline constexpr auto MAX_EFFECT_FLAG_BITS = 8;

inline constexpr auto MAX_EFFECT_DISPATCH_STRING_BITS = 10;

inline constexpr auto MAX_EFFECT_DISPATCH_STRINGS = ( 1 << MAX_EFFECT_DISPATCH_STRING_BITS );










//=============================================================================================================
// PROP TYPES
//=============================================================================================================
//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------

// This is the class that holds whatever data we're sending down to the client to make the effect.
class CEffectData
{
	[[= ks::reflect::NetTable{ .name = "DT_EffectData", .base = false } ]]
	// Six flat props reached through a dotted path: SENDINFO_NOCHECK( m_vOrigin.x ) and
	// RECVINFO( m_vOrigin.x ) both name the prop "m_vOrigin.x" in this table, not a sub-table.
	[[= ks::reflect::From<"m_vOrigin.x", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD_MP_INTEGRAL }>{} ]]
	[[= ks::reflect::From<"m_vOrigin.y", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD_MP_INTEGRAL }>{} ]]
	[[= ks::reflect::From<"m_vOrigin.z", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD_MP_INTEGRAL }>{} ]]
	[[= ks::reflect::From<"m_vStart.x", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD_MP_INTEGRAL }>{} ]]
	[[= ks::reflect::From<"m_vStart.y", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD_MP_INTEGRAL }>{} ]]
	[[= ks::reflect::From<"m_vStart.z", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD_MP_INTEGRAL }>{} ]]
	static constexpr bool ks_class = true;

public:
	Vector m_vOrigin;
	Vector m_vStart;
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NORMAL } ]] Vector m_vNormal;
	// Sent with SendPropQAngles, received with RecvPropQAngles, which is RecvPropVector.
	[[= ks::reflect::Net{ .bits = 7 } ]] QAngle m_vAngles;
	[[= ks::reflect::Net{ .bits = MAX_EFFECT_FLAG_BITS, .flags = SPROP_UNSIGNED } ]] int		m_fFlags;
	[[= ks::reflect::Net{ .bits = MAX_EDICT_BITS, .flags = SPROP_UNSIGNED, .wire = "entindex" } ]] int		m_nEntIndex;
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] float	m_flScale;
	[[= ks::reflect::Net{ .bits = 12, .low = 0.0f, .high = 1023.0f, .flags = SPROP_ROUNDDOWN } ]] float	m_flMagnitude;
	[[= ks::reflect::Net{ .bits = 10, .low = 0.0f, .high = 1023.0f, .flags = SPROP_ROUNDDOWN } ]] float	m_flRadius;
	[[= ks::reflect::Net{ .bits = 5 } ]] int		m_nAttachmentIndex;
	// Send/RecvPropIntWithMinusOneFlag are Send/RecvPropInt wrappers whose whole effect is the
	// default proxy, and this call site overrides it -- with a different function on each side.
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]]
	[[= ks::reflect::Proxy<SendProxy_ShortAddOne, ks::reflect::WireSide::Send>{} ]]
	short	m_nSurfaceProp;

	// Some TF2 specific things
	[[= ks::reflect::Net{ .bits = MAX_MODEL_INDEX_BITS, .flags = SPROP_UNSIGNED } ]] int		m_nMaterial;
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] int		m_nDamageType;
	[[= ks::reflect::Net{ .bits = 11, .flags = SPROP_UNSIGNED } ]] int		m_nHitBox;

	[[= ks::reflect::Net{ .bits = MAX_EDICT_BITS, .flags = SPROP_UNSIGNED } ]] int		m_nOtherEntIndex;
	
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] unsigned char	m_nColor;

	[[= ks::reflect::Net{} ]] bool	m_bPositionsAreRelativeToEntity;

// Don't mess with stuff below here. DispatchEffect handles all of this.
public:
	CEffectData();

	int GetEffectNameIndex() { return m_iEffectName; }

private:

		DECLARE_SERVERCLASS_NOBASE()

	[[= ks::reflect::Net{ .bits = MAX_EFFECT_DISPATCH_STRING_BITS, .flags = SPROP_UNSIGNED } ]] int m_iEffectName;	// Entry in the EffectDispatch network string table. The is automatically handled by DispatchEffect().
};

void DispatchEffect( const char *pName, const CEffectData &data );

void DispatchEffect( IRecipientFilter& filter, float flDelay, const char *pName, const CEffectData &data );

extern void LoadMapEntities( const char *pMapEntities );

extern void	DispatchObjectCollisionBox( edict_t *pent );

extern float DispatchObjectPhysicsVelocity( edict_t *pent, float moveTime );

extern ServerClass* DispatchGetObjectServerClass(edict_t *pent);

extern ServerClass* GetAllServerClasses();


extern void ClearEntities( void );

extern void FreeContainingEntity( edict_t *ed );



