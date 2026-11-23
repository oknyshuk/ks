// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "gametrace.h"
#include "vphysics_interface.h"
export module ks.game.igamemovement;

import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.strtools;
import ks.game.entitycore;
import ks.game.shareddefs;

// The movement interfaces both sides implement. They name the entity cores, not a side's entity
// classes, so one movement implementation can serve both.
export
{
enum
{
	WL_NotInWater=0,
	WL_Feet,
	WL_Waist,
	WL_Eyes
};

//-----------------------------------------------------------------------------
// An entity identifier that works in both game + client dlls
//-----------------------------------------------------------------------------

typedef CBaseHandle EntityHandle_t;

inline constexpr auto INVALID_ENTITY_HANDLE = INVALID_EHANDLE;

//-----------------------------------------------------------------------------
// Functions the engine provides to IGameMovement to assist in its movement.
//-----------------------------------------------------------------------------

// Which side's movement helper a handle stands for. Each side (client, server) has exactly one
// helper; the handles below are stateless and dispatch to it. The sides define the ks_mh_* functions
// in extern "C++" blocks; the client's are weak so a dedicated server links.
enum class MoveHelperSide : unsigned char { Client, Server };

extern "C++" {
	namespace ks_mh_client {
		[[gnu::weak]] char const* GetName( EntityHandle_t handle );
		[[gnu::weak]] void SetHost( CEntityCore *host );
		[[gnu::weak]] void ResetTouchList(  );
		[[gnu::weak]] bool AddToTouched( const CGameTrace& tr, const Vector& impactvelocity );
		[[gnu::weak]] void ProcessImpacts(  );
		[[gnu::weak]] void Con_NPrintf( int idx, const char *msg );
		[[gnu::weak]] void StartSound( const Vector& origin, int channel, char const* sample, float volume, soundlevel_t soundlevel, int fFlags, int pitch );
		[[gnu::weak]] void StartSound2( const Vector& origin, const char *soundname );
		[[gnu::weak]] void PlaybackEventFull( int flags, int clientindex, unsigned short eventindex, float delay, Vector& origin, Vector& angles, float fparam1, float fparam2, int iparam1, int iparam2, int bparam1, int bparam2 );
		[[gnu::weak]] bool PlayerFallingDamage(  );
		[[gnu::weak]] void PlayerSetAnimation( PLAYER_ANIM playerAnim );
		[[gnu::weak]] IPhysicsSurfaceProps * GetSurfaceProps(  );
		[[gnu::weak]] bool IsWorldEntity( const CBaseHandle &handle );
	}
	namespace ks_mh_server {
		[[gnu::weak]] char const* GetName( EntityHandle_t handle );
		[[gnu::weak]] void SetHost( CEntityCore *host );
		[[gnu::weak]] void ResetTouchList(  );
		[[gnu::weak]] bool AddToTouched( const CGameTrace& tr, const Vector& impactvelocity );
		[[gnu::weak]] void ProcessImpacts(  );
		[[gnu::weak]] void Con_NPrintf( int idx, const char *msg );
		[[gnu::weak]] void StartSound( const Vector& origin, int channel, char const* sample, float volume, soundlevel_t soundlevel, int fFlags, int pitch );
		[[gnu::weak]] void StartSound2( const Vector& origin, const char *soundname );
		[[gnu::weak]] void PlaybackEventFull( int flags, int clientindex, unsigned short eventindex, float delay, Vector& origin, Vector& angles, float fparam1, float fparam2, int iparam1, int iparam2, int bparam1, int bparam2 );
		[[gnu::weak]] bool PlayerFallingDamage(  );
		[[gnu::weak]] void PlayerSetAnimation( PLAYER_ANIM playerAnim );
		[[gnu::weak]] IPhysicsSurfaceProps * GetSurfaceProps(  );
		[[gnu::weak]] bool IsWorldEntity( const CBaseHandle &handle );
	}
}

class IMoveHelper
{
public:
	constexpr explicit IMoveHelper( MoveHelperSide side ) : m_side( side ) {}

#define KS_MH(CALL) ( m_side == MoveHelperSide::Client ? ks_mh_client::CALL : ks_mh_server::CALL )
	char const* GetName( EntityHandle_t handle ) const { return KS_MH( GetName( handle ) ); }
	void SetHost( CEntityCore *host ) { KS_MH( SetHost( host ) ); }
	void ResetTouchList(  ) { KS_MH( ResetTouchList(  ) ); }
	bool AddToTouched( const CGameTrace& tr, const Vector& impactvelocity ) { return KS_MH( AddToTouched( tr, impactvelocity ) ); }
	void ProcessImpacts(  ) { KS_MH( ProcessImpacts(  ) ); }
	// Numbered line printf
	void	Con_NPrintf( int idx, char const* fmt, ... )
	{
		char msg[8192];
		std::va_list marker;
		__builtin_va_start( marker, fmt );
		V_vsnprintf( msg, sizeof( msg ), fmt, marker );
		__builtin_va_end( marker );
		KS_MH( Con_NPrintf( idx, msg ) );
	}
	void StartSound( const Vector& origin, int channel, char const* sample, float volume, soundlevel_t soundlevel, int fFlags, int pitch ) { KS_MH( StartSound( origin, channel, sample, volume, soundlevel, fFlags, pitch ) ); }
	void StartSound( const Vector& origin, const char *soundname ) { KS_MH( StartSound2( origin, soundname ) ); }
	void PlaybackEventFull( int flags, int clientindex, unsigned short eventindex, float delay, Vector& origin, Vector& angles, float fparam1, float fparam2, int iparam1, int iparam2, int bparam1, int bparam2 ) { KS_MH( PlaybackEventFull( flags, clientindex, eventindex, delay, origin, angles, fparam1, fparam2, iparam1, iparam2, bparam1, bparam2 ) ); }
	bool PlayerFallingDamage(  ) { return KS_MH( PlayerFallingDamage(  ) ); }
	void PlayerSetAnimation( PLAYER_ANIM playerAnim ) { KS_MH( PlayerSetAnimation( playerAnim ) ); }
	IPhysicsSurfaceProps * GetSurfaceProps(  ) { return KS_MH( GetSurfaceProps(  ) ); }
	bool IsWorldEntity( const CBaseHandle &handle ) { return KS_MH( IsWorldEntity( handle ) ); }
#undef KS_MH

private:
	MoveHelperSide m_side;
};

//-----------------------------------------------------------------------------
// Name of the class implementing the game movement.
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Forward declarations.
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Purpose: Encapsulated input parameters to player movement.
//-----------------------------------------------------------------------------

class CMoveData
{
public:
	bool			m_bFirstRunOfFunctions : 1;
	bool			m_bGameCodeMovedPlayer : 1;
	bool			m_bNoAirControl : 1;

	EntityHandle_t	m_nPlayerHandle;	// edict index on server, client entity handle on client

	int				m_nImpulseCommand;	// Impulse command issued.
	QAngle			m_vecViewAngles;	// Command view angles (local space)
	QAngle			m_vecAbsViewAngles;	// Command view angles (world space)
	int				m_nButtons;			// Attack buttons.
	int				m_nOldButtons;		// From host_client->oldbuttons;
	float			m_flForwardMove;
	float			m_flSideMove;
	float			m_flUpMove;
	
	float			m_flMaxSpeed;
	float			m_flClientMaxSpeed;

	// Variables from the player edict (sv_player) or entvars on the client.
	// These are copied in here before calling and copied out after calling.
	Vector			m_vecVelocity;			// edict::velocity		// Current movement direction.
	Vector			m_vecTrailingVelocity;
	float			m_flTrailingVelocityTime;
	QAngle			m_vecAngles;			// edict::angles
	QAngle			m_vecOldAngles;
	
// Output only
	float			m_outStepHeight;	// how much you climbed this move
	Vector			m_outWishVel;		// This is where you tried 
	Vector			m_outJumpVel;		// This is your jump velocity

	// Movement constraints	(radius 0 means no constraint)
	Vector			m_vecConstraintCenter;
	float			m_flConstraintRadius;
	float			m_flConstraintWidth;
	float			m_flConstraintSpeedFactor;
	bool			m_bConstraintPastRadius;		///< If no, do no constraining past Radius.  If yes, cap them to SpeedFactor past radius

	void			SetAbsOrigin( const Vector &vec );
	const Vector	&GetAbsOrigin() const;

private:
	Vector			m_vecAbsOrigin;		// edict::origin
};

const Vector &CMoveData::GetAbsOrigin() const
{
	return m_vecAbsOrigin;
}

// This is implemented with a more exhaustive test in gamemovement.cpp.  We check if the origin being requested is
//  inside solid, which it never should be
void CMoveData::SetAbsOrigin( const Vector &vec )
{
	m_vecAbsOrigin = vec;
}

//-----------------------------------------------------------------------------
// Purpose: The basic player movement interface
//-----------------------------------------------------------------------------

// Stateless handle to a side's game movement; the side defines the ks_gmh_* functions (extern "C++").
// The client's are weak so a dedicated server links.
extern "C++" {
	namespace ks_gmh_client {
		[[gnu::weak]] void ProcessMovement( CPlayerMoveCore *pPlayer, CMoveData *pMove );
		[[gnu::weak]] void Reset(  );
		[[gnu::weak]] void StartTrackPredictionErrors( CPlayerMoveCore *pPlayer );
		[[gnu::weak]] void FinishTrackPredictionErrors( CPlayerMoveCore *pPlayer );
		[[gnu::weak]] void UnblockPusher( CPlayerMoveCore *pPlayer, CEntityCore *pPusher );
		[[gnu::weak]] void SetupMovementBounds( CMoveData *pMove );
	}
	namespace ks_gmh_server {
		[[gnu::weak]] void ProcessMovement( CPlayerMoveCore *pPlayer, CMoveData *pMove );
		[[gnu::weak]] void Reset(  );
		[[gnu::weak]] void StartTrackPredictionErrors( CPlayerMoveCore *pPlayer );
		[[gnu::weak]] void FinishTrackPredictionErrors( CPlayerMoveCore *pPlayer );
		[[gnu::weak]] void UnblockPusher( CPlayerMoveCore *pPlayer, CEntityCore *pPusher );
		[[gnu::weak]] void SetupMovementBounds( CMoveData *pMove );
	}
}

class IGameMovement
{
public:
	constexpr explicit IGameMovement( MoveHelperSide side ) : m_side( side ) {}

	void ProcessMovement( CPlayerMoveCore *pPlayer, CMoveData *pMove ) { ( m_side == MoveHelperSide::Client ? ks_gmh_client::ProcessMovement( pPlayer, pMove ) : ks_gmh_server::ProcessMovement( pPlayer, pMove ) ); }
	void Reset(  ) { ( m_side == MoveHelperSide::Client ? ks_gmh_client::Reset(  ) : ks_gmh_server::Reset(  ) ); }
	void StartTrackPredictionErrors( CPlayerMoveCore *pPlayer ) { ( m_side == MoveHelperSide::Client ? ks_gmh_client::StartTrackPredictionErrors( pPlayer ) : ks_gmh_server::StartTrackPredictionErrors( pPlayer ) ); }
	void FinishTrackPredictionErrors( CPlayerMoveCore *pPlayer ) { ( m_side == MoveHelperSide::Client ? ks_gmh_client::FinishTrackPredictionErrors( pPlayer ) : ks_gmh_server::FinishTrackPredictionErrors( pPlayer ) ); }
	void UnblockPusher( CPlayerMoveCore *pPlayer, CEntityCore *pPusher ) { ( m_side == MoveHelperSide::Client ? ks_gmh_client::UnblockPusher( pPlayer, pPusher ) : ks_gmh_server::UnblockPusher( pPlayer, pPusher ) ); }
	void SetupMovementBounds( CMoveData *pMove ) { ( m_side == MoveHelperSide::Client ? ks_gmh_client::SetupMovementBounds( pMove ) : ks_gmh_server::SetupMovementBounds( pMove ) ); }

private:
	MoveHelperSide m_side;
};

}
