// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "declare_class.h"
#include "eiface.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "vphysics/friction.h"
#include "vphysics_interface.h"
#include "vscript/ivscript.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "shareddefs.h"
#include "util.h"
#include "vscript_game.h"
module ks.server:trains_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.tslist;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.exprevaluator;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.strtools;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :cstrike15.bot.bot;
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

inline constexpr auto SF_PLAT_TOGGLE = 0x0001;

typedef enum { TRAIN_SAFE, TRAIN_BLOCKING, TRAIN_FOLLOWING } TRAIN_CODE;

// The entity classes of trains.cpp (their members are defined there), visible to :entity_kinds.

class CBasePlatTrain : public CBaseToggle
{
	[[no_unique_address]] ks::kind_stamp< CBasePlatTrain > m_kindStamp{ this };
	[[= ks::reflect::KeyFrom<"m_flLip", ks::reflect::Key{ .name = "lip" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_flWait", ks::reflect::Key{ .name = "wait" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_flHeight", ks::reflect::Key{ .name = "height" } >{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBasePlatTrain, CBaseToggle );

public:
	~CBasePlatTrain();
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	void Precache_Impl( void );

	// This is done to fix spawn flag collisions between this class and a derived class
	bool IsTogglePlat( void );
	bool IsTogglePlat_Impl( void ) { return (m_spawnflags & SF_PLAT_TOGGLE) ? true : false; }

	DECLARE_DATADESC();

	void	PlayMovingSound();
	void	StopMovingSound();

	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "noise1" } ]] string_t	m_NoiseMoving;	// sound a plat makes while moving
	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "noise2" } ]] string_t	m_NoiseArrived;

	CSoundPatch *m_pMovementSound;

	[[= ks::reflect::Key{ .name = "volume" } ]] float	m_volume;			// Sound volume
	float	m_flTWidth;
	float	m_flTLength;
};

class CFuncPlat : public CBasePlatTrain
{
	[[no_unique_address]] ks::kind_stamp< CFuncPlat > m_kindStamp{ this };
public:
	~CFuncPlat();
private:
	DECLARE_CLASS( CFuncPlat, CBasePlatTrain );
public:
	void Spawn_Impl( void );
	void Precache_Impl( void );
	bool CreateVPhysics_Impl();
	void Setup( void );

	void Blocked_Impl( CBaseEntity *pOther );
	void PlatUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	void	CallGoDown( void ) { GoDown(); }
	void	CallHitTop( void  ) { HitTop(); }
	void	CallHitBottom( void ) { HitBottom(); }

	void GoUp( void );
	void GoUp_Impl( void );
	void GoDown( void );
	void GoDown_Impl( void );
	void HitTop( void );
	void HitTop_Impl( void );
	void HitBottom( void );
	void HitBottom_Impl( void );

	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "GoUp", .type = FIELD_VOID } ]] void InputGoUp(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "GoDown", .type = FIELD_VOID } ]] void InputGoDown(inputdata_t &data);

	DECLARE_DATADESC();

private:

	string_t m_sNoise;
};

class CPlatTrigger : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CPlatTrigger > m_kindStamp{ this };
public:
	~CPlatTrigger();
private:
	DECLARE_CLASS( CPlatTrigger, CBaseEntity );
public:
	int	ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() | FCAP_DONT_SAVE; }
	void SpawnInsideTrigger( CFuncPlat *pPlatform );
	void Touch_Impl( CBaseEntity *pOther );
	CFuncPlat *m_pPlatform;
};

class CFuncPlatRot : public CFuncPlat
{
	[[no_unique_address]] ks::kind_stamp< CFuncPlatRot > m_kindStamp{ this };
public:
	~CFuncPlatRot();
private:
	DECLARE_CLASS( CFuncPlatRot, CFuncPlat );
public:
	void Spawn_Impl( void );
	void SetupRotation( void );

	void	GoUp_Impl( void );
	void	GoDown_Impl( void );
	void	HitTop_Impl( void );
	void	HitBottom_Impl( void );
	
	void			RotMove( QAngle &destAngle, float time );
	DECLARE_DATADESC();

	QAngle	m_end, m_start;
};

class CFuncTrain : public CBasePlatTrain
{
	[[no_unique_address]] ks::kind_stamp< CFuncTrain > m_kindStamp{ this };
public:
	~CFuncTrain();
private:
	DECLARE_CLASS( CFuncTrain, CBasePlatTrain );
public:
	void Spawn_Impl( void );
	void Precache_Impl( void );
	void Activate_Impl( void );
	void OnRestore_Impl( void );

	void SetupTarget( void );
	void Blocked_Impl( CBaseEntity *pOther );
	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	void Wait( void );
	void Next( void );

	//Inputs
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "Start", .type = FIELD_VOID } ]] void InputStart(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "Stop", .type = FIELD_VOID } ]] void InputStop(inputdata_t &data);

	void Start( void );
	void Stop( void );

	DECLARE_DATADESC();

public:
	EHANDLE		m_hCurrentTarget;
	
	bool		m_activated;
	EHANDLE		m_hEnemy;
	[[= ks::reflect::Key{ .name = "dmg" } ]] float		m_flBlockDamage;		// Damage to inflict when blocked.
	float		m_flNextBlockTime;
	string_t m_iszLastTarget;

};

class CFuncTrainControls : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncTrainControls > m_kindStamp{ this };
public:
	~CFuncTrainControls();
private:
	DECLARE_CLASS( CFuncTrainControls, CBaseEntity );
public:
	void Spawn_Impl( void );
	void Find( void );

};

class CFuncTrackChange : public CFuncPlatRot
{
	[[no_unique_address]] ks::kind_stamp< CFuncTrackChange > m_kindStamp{ this };
public:
	~CFuncTrackChange();
private:
	DECLARE_CLASS( CFuncTrackChange, CFuncPlatRot );
public:
	void Spawn_Impl( void );
	void Precache_Impl( void );

//	virtual void	Blocked( void );
	void	GoUp_Impl( void );
	void	GoDown_Impl( void );

	void			Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void			Find( void );
	TRAIN_CODE		EvaluateTrain( CPathTrack *pcurrent );
	void			UpdateTrain( QAngle &dest );
	void	HitBottom_Impl( void );
	void	HitTop_Impl( void );
	void			Touch_Impl( CBaseEntity *pOther );
	void UpdateAutoTargets( int toggleState );
	void UpdateAutoTargets_Impl( int toggleState );
	bool	IsTogglePlat_Impl( void ) { return true; }

	void			DisableUse( void ) { m_use = 0; }
	void			EnableUse( void ) { m_use = 1; }
	int				UseEnabled( void ) { return m_use; }

	DECLARE_DATADESC();

	CPathTrack		*m_trackTop;
	CPathTrack		*m_trackBottom;

	CFuncTrackTrain	*m_train;

	[[= ks::reflect::Key{ .name = "toptrack", .global = true } ]] string_t		m_trackTopName;
	[[= ks::reflect::Key{ .name = "bottomtrack", .global = true } ]] string_t		m_trackBottomName;
	[[= ks::reflect::Key{ .name = "train", .global = true } ]] string_t		m_trainName;
	TRAIN_CODE		m_code;
	int				m_targetState;
	int				m_use;
};

class CFuncTrackAuto : public CFuncTrackChange
{
	[[no_unique_address]] ks::kind_stamp< CFuncTrackAuto > m_kindStamp{ this };
public:
	~CFuncTrackAuto();
private:
	DECLARE_CLASS( CFuncTrackAuto, CFuncTrackChange );
public:
	void			Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void	UpdateAutoTargets_Impl( int toggleState );
	[[= ks::reflect::Input{ .name = "Trigger", .type = FIELD_VOID } ]] void			TriggerTrackChange( inputdata_t &inputdata );

	DECLARE_DATADESC();
};
