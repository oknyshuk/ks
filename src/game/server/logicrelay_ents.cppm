// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2008 Valve Corporation

module;
#include "eiface.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "util.h"
#include "datacache/imdlcache.h"
#include "edict.h"
#include "networkvar.h"
#include "stringregistry.h"
#include "declare_class.h"
#include "igameevents.h"
#include "vscript/ivscript.h"
#include "ai_criteria.h"
#include "vscript_game.h"
#include "server_class.h"
#include "reflect_sendtable.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "shake.h"
#include "keyframe/keyframe.h"
module ks.server:logicrelay_ents;

import ks.core.dbg;
import ks.platform;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.scratcharena;
import ks.core.vprof;
import ks.game.entity_cast;
import ks.tier1.convar;
import ks.tier1.keyvalues;
import ks.tier1.strtools;
import ks.core.basetypes;
import ks.tier1.icvar;
import ks.tier1.createinterface;
import ks.tier1.registry;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.tier1.vector_ops;
import ks.math.mathlib;
import ks.core.threadtools;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.kvpacker;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.core.platform;
import ks.tier1.iconvar;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
import :cstrike15.bot.bot;
import :cstrike15.bot.cs_bot;
import :cstrike15.gamerules;
import :cstrike15.hostage.cs_simple_hostage;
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

inline constexpr auto MATERIAL_MODIFY_STRING_SIZE = 255;

inline constexpr auto SF_ENVTEXT_ALLPLAYERS = 0x0001;

inline constexpr auto SF_PTEAM_FIREONCE = 0x0001;

inline constexpr auto SF_PTEAM_GIB = 0x0004;

inline constexpr auto SF_PTEAM_KILL = 0x0002;

inline constexpr auto SF_SCORE_NEGATIVE = 0x0001;

inline constexpr auto SF_SCORE_TEAM = 0x0002;

// The entity classes of logicrelay.cpp (their members are defined there), visible to :entity_kinds.

class CRuleBrushEntity : public CRuleEntity
{
	[[no_unique_address]] ks::kind_stamp< CRuleBrushEntity > m_kindStamp{ this };
public:
	~CRuleBrushEntity();
private:
public:
	DECLARE_CLASS( CRuleBrushEntity, CRuleEntity );

	void		Spawn_Impl( void );

private:
};

class CGameScore : public CRulePointEntity
{
	[[no_unique_address]] ks::kind_stamp< CGameScore > m_kindStamp{ this };
public:
	~CGameScore();
private:
public:
	DECLARE_CLASS( CGameScore, CRulePointEntity );
	DECLARE_DATADESC();

	void	Spawn_Impl( void );
	void	Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	using BaseClass::KeyValue_Impl;
	bool	KeyValue_Impl( const char *szKeyName, const char *szValue );

	inline	int		Points( void ) { return m_Score; }
	inline	bool	AllowNegativeScore( void ) { return m_spawnflags & SF_SCORE_NEGATIVE; }
	inline	int		AwardToTeam( void ) { return (m_spawnflags & SF_SCORE_TEAM); }

	inline	void	SetPoints( int points ) { m_Score = points; }

	[[= ks::reflect::Input{ .name = "ApplyScore", .type = FIELD_VOID } ]] void InputApplyScore( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "AddScoreTerrorist", .type = FIELD_VOID } ]] void InputAddScoreTerrorist( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "AddScoreCT", .type = FIELD_VOID } ]] void InputAddScoreCT( inputdata_t &inputdata );

private:
};

class CGameMoney : public CRulePointEntity
{
	[[no_unique_address]] ks::kind_stamp< CGameMoney > m_kindStamp{ this };
public:
	~CGameMoney();
private:
public:
	DECLARE_CLASS( CGameMoney, CRulePointEntity );
	DECLARE_DATADESC();

	void	Spawn_Impl( void );
	inline	int		Money( void ) { return m_nMoney; }

	[[= ks::reflect::Input{ .name = "SetMoneyAmount", .type = FIELD_INTEGER } ]] void InputSetMoneyAmount( inputdata_t &inputdata );

	void InputSetTeamMoneyTerrorist( inputdata_t &inputdata );
	void InputSetTeamMoneyCT( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "AddTeamMoneyTerrorist", .type = FIELD_VOID } ]] void InputAddTeamMoneyTerrorist( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "AddTeamMoneyCT", .type = FIELD_VOID } ]] void InputAddTeamMoneyCT( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "AddMoneyPlayer", .type = FIELD_VOID } ]] void InputAddMoneyPlayer( inputdata_t &inputdata );

private:
	[[= ks::reflect::Key{ .name = "Money" } ]] int m_nMoney;
	[[= ks::reflect::Key{ .name = "AwardText" } ]] string_t		m_strAwardText;
};

class CGameEnd : public CRulePointEntity
{
	[[no_unique_address]] ks::kind_stamp< CGameEnd > m_kindStamp{ this };
public:
	~CGameEnd();
private:
	DECLARE_CLASS( CGameEnd, CRulePointEntity );

public:
	DECLARE_DATADESC();

	[[= ks::reflect::Input{ .name = "EndGame", .type = FIELD_VOID } ]] void	InputGameEnd( inputdata_t &inputdata );
	void	Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
private:
};

class CGameRoundEnd : public CRulePointEntity , public CGameEventListener
{
	[[no_unique_address]] ks::kind_stamp< CGameRoundEnd > m_kindStamp{ this };
public:
	~CGameRoundEnd();
private:
	DECLARE_CLASS( CGameRoundEnd, CRulePointEntity );

public:
	DECLARE_DATADESC();

	CGameRoundEnd();
	void FireGameEvent( IGameEvent *event );

	[[= ks::reflect::Input{ .name = "EndRound_Draw", .type = FIELD_FLOAT } ]] void	InputEndRound_Draw( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EndRound_TerroristsWin", .type = FIELD_FLOAT } ]] void	InputEndRound_TerroristsWin( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EndRound_CounterTerroristsWin", .type = FIELD_FLOAT } ]] void	InputEndRound_CounterTerroristsWin( inputdata_t &inputdata );
private:
	[[= ks::reflect::Key{ .name = "OnRoundEnded" } ]] COutputEvent	m_OnRoundEnded;
	//m_OnForcedInteractionFinished.FireOutput( this, this );
};

class CGameText : public CRulePointEntity
{
	[[no_unique_address]] ks::kind_stamp< CGameText > m_kindStamp{ this };
public:
	~CGameText();
private:
	[[= ks::reflect::KeyFrom<"m_textParms.channel", ks::reflect::Key{ .name = "channel" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_textParms.x", ks::reflect::Key{ .name = "x" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_textParms.y", ks::reflect::Key{ .name = "y" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_textParms.effect", ks::reflect::Key{ .name = "effect" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_textParms.fadeinTime", ks::reflect::Key{ .name = "fadein" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_textParms.fadeoutTime", ks::reflect::Key{ .name = "fadeout" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_textParms.holdTime", ks::reflect::Key{ .name = "holdtime" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_textParms.fxTime", ks::reflect::Key{ .name = "fxtime" } >{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CGameText, CRulePointEntity );

	using BaseClass::KeyValue_Impl;
	bool	KeyValue_Impl( const char *szKeyName, const char *szValue );

	DECLARE_DATADESC();

	inline	bool	MessageToAll( void ) { return (m_spawnflags & SF_ENVTEXT_ALLPLAYERS); }
	inline	void	MessageSet( const char *pMessage ) { m_iszMessage = AllocPooledString(pMessage); }
	inline	const char *MessageGet( void )	{ return STRING( m_iszMessage ); }

	[[= ks::reflect::Input{ .name = "Display", .type = FIELD_VOID } ]] void InputDisplay( inputdata_t &inputdata );
	void Display( CBaseEntity *pActivator );
	[[= ks::reflect::Input{ .name = "SetText", .type = FIELD_STRING } ]] void InputSetText ( inputdata_t &inputdata );
	void SetText( const char* pszStr );
	[[= ks::reflect::Input{ .name = "SetPosX", .type = FIELD_FLOAT } ]] void InputSetPosX( inputdata_t &inputdata );
	void SetPosX( float flPosX );
	[[= ks::reflect::Input{ .name = "SetPosY", .type = FIELD_FLOAT } ]] void InputSetPosY( inputdata_t &inputdata );
	void SetPosY( float flPosY );
	[[= ks::reflect::Input{ .name = "SetTextColor", .type = FIELD_COLOR32 } ]] void InputSetTextColor( inputdata_t &inputdata );
	void SetTextColor( color32 color );
	[[= ks::reflect::Input{ .name = "SetTextColor2", .type = FIELD_COLOR32 } ]] void InputSetTextColor2( inputdata_t &inputdata );
	void SetTextColor2( color32 color );

	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
	{
		Display( pActivator );
	}

private:

	[[= ks::reflect::Key{ .name = "message" } ]] string_t m_iszMessage;
	hudtextparms_t	m_textParms;
};

class CGamePlayerZone : public CRuleBrushEntity
{
	[[no_unique_address]] ks::kind_stamp< CGamePlayerZone > m_kindStamp{ this };
public:
	~CGamePlayerZone();
private:
public:
	DECLARE_CLASS( CGamePlayerZone, CRuleBrushEntity );
	[[= ks::reflect::Input{ .name = "CountPlayersInZone", .type = FIELD_VOID } ]] void InputCountPlayersInZone( inputdata_t &inputdata );

	DECLARE_DATADESC();

private:

	[[= ks::reflect::Key{ .name = "OnPlayerInZone" } ]] COutputEvent m_OnPlayerInZone;
	[[= ks::reflect::Key{ .name = "OnPlayerOutZone" } ]] COutputEvent m_OnPlayerOutZone;

	[[= ks::reflect::Key{ .name = "PlayersInCount" } ]] COutputInt m_PlayersInCount;
	[[= ks::reflect::Key{ .name = "PlayersOutCount" } ]] COutputInt m_PlayersOutCount;
};

class CGamePlayerTeam : public CRulePointEntity
{
	[[no_unique_address]] ks::kind_stamp< CGamePlayerTeam > m_kindStamp{ this };
public:
	~CGamePlayerTeam();
private:
public:
	DECLARE_CLASS( CGamePlayerTeam, CRulePointEntity );

	void		Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

private:

	inline bool RemoveOnFire( void ) { return (m_spawnflags & SF_PTEAM_FIREONCE) ? true : false; }
	inline bool ShouldKillPlayer( void ) { return (m_spawnflags & SF_PTEAM_KILL) ? true : false; }
	inline bool ShouldGibPlayer( void ) { return (m_spawnflags & SF_PTEAM_GIB) ? true : false; }
	
	const char *TargetTeamName( const char *pszTargetName, CBaseEntity *pActivator );
};

class CMaterialModifyControl : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CMaterialModifyControl > m_kindStamp{ this };
public:
	~CMaterialModifyControl();
private:
	[[= ks::reflect::NetTable{ .name = "DT_MaterialModifyControl" } ]]
	static constexpr bool ks_class = true;

public:

	DECLARE_CLASS( CMaterialModifyControl, CBaseEntity );

	CMaterialModifyControl();

	void Spawn_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	int UpdateTransmitState_Impl();
	int ShouldTransmit_Impl( const CCheckTransmitInfo *pInfo );

	[[= ks::reflect::Input{ .name = "SetMaterialVar", .type = FIELD_STRING } ]] void SetMaterialVar( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetMaterialVarToCurrentTime", .type = FIELD_VOID } ]] void SetMaterialVarToCurrentTime( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StartAnimSequence", .type = FIELD_STRING } ]] void InputStartAnimSequence( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StartFloatLerp", .type = FIELD_STRING } ]] void InputStartFloatLerp( inputdata_t &inputdata );

	int	ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION; }

	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

private:
	[[= ks::reflect::Net{} ]] ks::net::string< MATERIAL_MODIFY_STRING_SIZE > m_szMaterialName{ this };
	[[= ks::reflect::Net{} ]] ks::net::string< MATERIAL_MODIFY_STRING_SIZE > m_szMaterialVar{ this };
	[[= ks::reflect::Net{} ]] ks::net::string< MATERIAL_MODIFY_STRING_SIZE > m_szMaterialVarValue{ this };
	[[= ks::reflect::Net{ .bits = 8 } ]] ks::net::var< int > m_iFrameStart{ this };
	[[= ks::reflect::Net{ .bits = 8 } ]] ks::net::var< int > m_iFrameEnd{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bWrap{ this };
	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flFramerate{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bNewAnimCommandsSemaphore{ this };
	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flFloatLerpStartValue{ this };
	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flFloatLerpEndValue{ this };
	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flFloatLerpTransitionTime{ this };
	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nModifyMode{ this };
};

class CMessageEntity : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CMessageEntity > m_kindStamp{ this };
public:
	~CMessageEntity();
private:
	DECLARE_CLASS( CMessageEntity, CPointEntity );

public:
	void	Spawn_Impl( void );
	void	Activate_Impl( void );
	void	Think_Impl( void );
	void	DrawOverlays(void);

	void UpdateOnRemove_Impl();

	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void	InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void	InputDisable( inputdata_t &inputdata );

	DECLARE_DATADESC();

protected:
	[[= ks::reflect::Key{ .name = "radius" } ]] int				m_radius;
	[[= ks::reflect::Key{ .name = "message" } ]] string_t		m_messageText;
	bool			m_drawText;
	[[= ks::reflect::Key{ .name = "developeronly" } ]] bool			m_bDeveloperOnly;
	bool			m_bEnabled;
};

class CTriggerBrush : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CTriggerBrush > m_kindStamp{ this };
public:
	~CTriggerBrush();
private:
	//
	// Filters controlling what this trigger responds to.
	//
	enum TriggerFilters_e
	{
		TRIGGER_IGNOREPLAYERS	= 0x01,
		TRIGGER_IGNORENPCS		= 0x02,
		TRIGGER_IGNOREPUSHABLES	= 0x04,
		TRIGGER_IGNORETOUCH		= 0x08,
		TRIGGER_IGNOREUSE		= 0x10,
		TRIGGER_IGNOREALL		= 0x20,
	};

public:
	DECLARE_CLASS( CTriggerBrush, CBaseEntity );

	// engine inputs
	void Spawn_Impl( void );
	void StartTouch_Impl( CBaseEntity *pOther );
	void EndTouch_Impl( CBaseEntity *pOther );
	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	// input filtering (use/touch/blocked)
	bool PassesInputFilter( CBaseEntity *pOther, int filter );

	// input functions
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata )
	{
		RemoveFlag( FL_DONTTOUCH );
	}

	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata )
	{
		// this ensures that all the remaining EndTouch() calls still get passed through
		AddFlag( FL_DONTTOUCH );
	}

	// outputs
	[[= ks::reflect::Key{ .name = "OnStartTouch" } ]] COutputEvent m_OnStartTouch;
	[[= ks::reflect::Key{ .name = "OnEndTouch" } ]] COutputEvent m_OnEndTouch;
	[[= ks::reflect::Key{ .name = "OnUse" } ]] COutputEvent m_OnUse;

	// data
	[[= ks::reflect::Key{ .name = "InputFilter" } ]] int m_iInputFilter;
	[[= ks::reflect::Key{ .name = "DontMessageParent" } ]] int m_iDontMessageParent;

	DECLARE_DATADESC();
};

class CPathKeyFrame : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CPathKeyFrame > m_kindStamp{ this };
public:
	~CPathKeyFrame();
private:
public:
	DECLARE_CLASS( CPathKeyFrame, CLogicalEntity );

	void Spawn_Impl( void );
	void Activate_Impl( void );
	void Link( void );

	Vector m_Origin;
	QAngle m_Angles;	// euler angles PITCH YAW ROLL (Y Z X)
	Quaternion m_qAngle;	// quaternion angle (generated from m_Angles)

	[[= ks::reflect::Key{ .name = "NextKey" } ]] string_t m_iNextKey;
	float m_flNextTime;

	CPathKeyFrame *NextKey( int direction );
	CPathKeyFrame *PrevKey( int direction );

	float Speed( void ) { return m_flSpeed; }
	void SetKeyAngles( QAngle angles );

	CPathKeyFrame *InsertNewKey( Vector newPos, QAngle newAngles );
	void CalculateFrameDuration( void );

protected:
	CPathKeyFrame *m_pNextKey;
	CPathKeyFrame *m_pPrevKey;

	[[= ks::reflect::Key{ .name = "MoveSpeed" } ]] float m_flSpeed;

	DECLARE_DATADESC();
};

class CBaseMoveBehavior : public CPathKeyFrame
{
	[[no_unique_address]] ks::kind_stamp< CBaseMoveBehavior > m_kindStamp{ this };
public:
	~CBaseMoveBehavior();
private:
public:
	DECLARE_CLASS( CBaseMoveBehavior, CPathKeyFrame );

	void Spawn_Impl( void );
	void Activate_Impl( void );
	void MoveDone_Impl( void );
	float SetObjectPhysicsVelocity( float moveTime );

	// methods
	bool StartMoving( int direction );
	void StopMoving( void );
	bool IsMoving_Impl( void );

	// derived classes should override this to get notification of arriving at new keyframes
//	virtual void ArrivedAtKeyFrame( CPathKeyFrame * ) {}

	bool IsAtSequenceStart( void );
	bool IsAtSequenceEnd( void );

	// interpolation functions
//	int m_iTimeModifier;
	[[= ks::reflect::Key{ .name = "PositionInterpolator" } ]] int m_iPositionInterpolator;
	[[= ks::reflect::Key{ .name = "RotationInterpolator" } ]] int m_iRotationInterpolator;

	// animation vars
	float m_flAnimStartTime;
	float m_flAnimEndTime;
	float m_flAverageSpeedAcrossFrame; // for advancing time with speed (not the normal visa-versa)
	CPathKeyFrame *m_pCurrentKeyFrame;	// keyframe currently moving from
	CPathKeyFrame *m_pTargetKeyFrame;	// keyframe being moved to
	CPathKeyFrame *m_pPreKeyFrame, *m_pPostKeyFrame;	// pre- and post-keyframe's for spline interpolation
	float m_flTimeIntoFrame;

	int m_iDirection;		// 1 for forward, -1 for backward, and 0 for at rest

	float CalculateTimeAdvancementForSpeed( float moveTime, float speed );

	DECLARE_DATADESC();
};
