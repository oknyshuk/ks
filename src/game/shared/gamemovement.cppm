// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "declare_class.h"
#include "engine/IEngineTrace.h"
#include "gametrace.h"
#include "globalvars_base.h"
export module ks.game.gamemovement;

import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.game.shareddefs;
import ks.game.entitycore;
export import ks.game.igamemovement;

// Player movement, written against the entity and player cores and compiled once. Each side
// derives its CCSGameMovement from it and supplies GameMovementServices.
export
{
inline constexpr auto CTEXTURESMAX = 512; // max number of textures loaded
inline constexpr auto CBTEXTURENAMEMAX = 13; // only load first n chars of name

inline constexpr auto GAMEMOVEMENT_DUCK_TIME = 1000; // ms
inline constexpr auto GAMEMOVEMENT_JUMP_TIME = 510; // ms approx - based on the 21 unit height jump
inline constexpr auto GAMEMOVEMENT_JUMP_HEIGHT = 21.0f; // units
inline constexpr auto GAMEMOVEMENT_TIME_TO_UNDUCK_MSECS = ( TIME_TO_UNDUCK_MSECS ); // ms
inline constexpr auto GAMEMOVEMENT_TIME_TO_UNDUCK_MSECS_INV = ( GAMEMOVEMENT_DUCK_TIME - GAMEMOVEMENT_TIME_TO_UNDUCK_MSECS );

enum
{
	SPEED_CROPPED_RESET = 0,
	SPEED_CROPPED_DUCK = 1,
	SPEED_CROPPED_WEAPON = 2,
};

// The side's ConVars that movement reads. ConVars register with a side, so they cannot be defined
// here.
// Set to false to A/B the movement optimizations.
inline constexpr bool g_bMovementOptimizations = true;

struct MoveConVars
{
	ConVar *sv_accelerate, *sv_airaccelerate, *sv_bounce, *sv_friction, *sv_gravity;
	ConVar *sv_ladder_angle, *sv_ladder_dampen, *sv_ladder_scale_speed;
	ConVar *sv_maxspeed, *sv_maxvelocity, *sv_noclipaccelerate, *sv_noclipspeed, *sv_optimizedmovement;
	ConVar *sv_rollangle, *sv_rollspeed, *sv_specaccelerate, *sv_specnoclip, *sv_specspeed, *sv_stopspeed;
	ConVar *view_punch_decay, *developer;
};

// What CGameMovement needs from the side it runs on. Each side's CCSGameMovement passes one.
struct GameMovementServices
{
	CGlobalVarsBase *( *Globals )();
	IEngineTrace *( *EngineTrace )();
	IMoveHelper *( *MoveHelper )();
	const CViewVectors *( *ViewVectors )();
	CEntityCore *( *TraceEntity )( const CGameTrace &tr ); // the entity a trace hit
	bool ( *HitWorld )( const CGameTrace &tr );
	CPlayerMoveCore *( *PlayerFromHandle )( const CBaseHandle &h );
	TraceFilterView ( *LockTraceFilter )( const CBaseHandle &hPlayer, int collisionGroup );
	void ( *UnlockTraceFilter )(); // releases the filter of the latest LockTraceFilter

	// What movement does differently on each side.
	void ( *CountTraces )( CPlayerMoveCore *player, int nTraces );
	void ( *Splash )( CPlayerMoveCore *player );
	bool ( *ShouldCheckStuck )();
	bool ( *DeflectGrenade )( CEntityCore *pEnt ); // true: the grenade was pushed away, do not stand on it
	void ( *OnGroundSurface )( CPlayerMoveCore *player, const CGameTrace &pm );
	void ( *FallRumble )( CPlayerMoveCore *player, float fvol );
	void ( *OriginChanged )( CPlayerMoveCore *player ); // a duck moved the origin outside prediction

	MoveConVars cv;
	MoveHelperSide side;
};

class CGameMovement;

// The side's overrides of the movement hooks. Each side (client, server) defines its own set
// in extern "C++" blocks; the client's are weak so a dedicated server links.
extern "C++" {
	namespace ks_gm_client {
		[[gnu::weak]] void Accelerate( CGameMovement &self, Vector& wishdir, float wishspeed, float accel );
		[[gnu::weak]] void AirMove( CGameMovement &self );
		[[gnu::weak]] bool CanAccelerate( CGameMovement &self );
		[[gnu::weak]] bool CanUnduck( CGameMovement &self );
		[[gnu::weak]] bool CheckJumpButton( CGameMovement &self );
		[[gnu::weak]] void CheckParameters( CGameMovement &self );
		[[gnu::weak]] float ClimbSpeed( CGameMovement &self );
		[[gnu::weak]] void Duck( CGameMovement &self );
		[[gnu::weak]] void FinishDuck( CGameMovement &self );
		[[gnu::weak]] void FinishUnDuck( CGameMovement &self );
		[[gnu::weak]] float LadderDistance( CGameMovement &self );
		[[gnu::weak]] float LadderLateralMultiplier( CGameMovement &self );
		[[gnu::weak]] unsigned int LadderMask( CGameMovement &self );
		[[gnu::weak]] bool LadderMove( CGameMovement &self );
		[[gnu::weak]] void OnJump( CGameMovement &self, float fImpulse );
		[[gnu::weak]] bool OnLadder( CGameMovement &self, trace_t &trace );
		[[gnu::weak]] void OnLand( CGameMovement &self, float fVelocity );
		[[gnu::weak]] void PlayerMove( CGameMovement &self );
		[[gnu::weak]] unsigned int PlayerSolidMask( CGameMovement &self, bool brushOnly, CPlayerMoveCore *testPlayer );
		[[gnu::weak]] void ReduceTimers( CGameMovement &self );
		[[gnu::weak]] void WalkMove( CGameMovement &self );
	}
	namespace ks_gm_server {
		[[gnu::weak]] void Accelerate( CGameMovement &self, Vector& wishdir, float wishspeed, float accel );
		[[gnu::weak]] void AirMove( CGameMovement &self );
		[[gnu::weak]] bool CanAccelerate( CGameMovement &self );
		[[gnu::weak]] bool CanUnduck( CGameMovement &self );
		[[gnu::weak]] bool CheckJumpButton( CGameMovement &self );
		[[gnu::weak]] void CheckParameters( CGameMovement &self );
		[[gnu::weak]] float ClimbSpeed( CGameMovement &self );
		[[gnu::weak]] void Duck( CGameMovement &self );
		[[gnu::weak]] void FinishDuck( CGameMovement &self );
		[[gnu::weak]] void FinishUnDuck( CGameMovement &self );
		[[gnu::weak]] float LadderDistance( CGameMovement &self );
		[[gnu::weak]] float LadderLateralMultiplier( CGameMovement &self );
		[[gnu::weak]] unsigned int LadderMask( CGameMovement &self );
		[[gnu::weak]] bool LadderMove( CGameMovement &self );
		[[gnu::weak]] void OnJump( CGameMovement &self, float fImpulse );
		[[gnu::weak]] bool OnLadder( CGameMovement &self, trace_t &trace );
		[[gnu::weak]] void OnLand( CGameMovement &self, float fVelocity );
		[[gnu::weak]] void PlayerMove( CGameMovement &self );
		[[gnu::weak]] unsigned int PlayerSolidMask( CGameMovement &self, bool brushOnly, CPlayerMoveCore *testPlayer );
		[[gnu::weak]] void ReduceTimers( CGameMovement &self );
		[[gnu::weak]] void WalkMove( CGameMovement &self );
	}
}

class CGameMovement
{
public:
	DECLARE_CLASS_NOBASE( CGameMovement );
	
	explicit CGameMovement( const GameMovementServices &services );
	~CGameMovement( void );

	void	ProcessMovement( CPlayerMoveCore *pPlayer, CMoveData *pMove );
	void	Reset( void );
	void	StartTrackPredictionErrors( CPlayerMoveCore *pPlayer );
	void	FinishTrackPredictionErrors( CPlayerMoveCore *pPlayer );
	void	DiffPrint( char const *fmt, ... );
	const Vector&	GetPlayerMins( bool ducked ) const;
	const Vector&	GetPlayerMaxs( bool ducked ) const;
	const Vector&	GetPlayerViewOffset( bool ducked ) const;
	void SetupMovementBounds( CMoveData *pMove );

	bool		IsMovingPlayerStuck( void ) const;
	CPlayerMoveCore *GetMovingPlayer( void ) const;
	void		UnblockPusher( CPlayerMoveCore *pPlayer, CEntityCore *pPusher );

// For sanity checking getting stuck on CMoveData::SetAbsOrigin
	void			TracePlayerBBox( const Vector& start, const Vector& end, unsigned int fMask, int collisionGroup, trace_t& pm );

	// wrapper around tracehull to allow tracelistdata optimizations
	void			GameMovementTraceHull( const Vector& start, const Vector& end, const Vector &mins, const Vector &maxs, unsigned int fMask, TraceFilterView pFilter, trace_t *pTrace );

	unsigned int PlayerSolidMask( bool brushOnly = false, CPlayerMoveCore *testPlayer = nullptr ) const;	///< returns the solid mask for the given player, so bots can have a more-restrictive set
	CPlayerMoveCore		*player;
	CMoveData *GetMoveData() { return mv; }

	// Calls the side's (Counter-Strike) version of the movement hooks it overrides
	void Accelerate_dyn( Vector& wishdir, float wishspeed, float accel );
	void AirMove_dyn(  );
	bool CanAccelerate_dyn(  );
	bool CanUnduck_dyn(  );
	bool CheckJumpButton_dyn(  );
	void CheckParameters_dyn(  );
	float ClimbSpeed_dyn(  ) const;
	void Duck_dyn(  );
	void FinishDuck_dyn(  );
	void FinishUnDuck_dyn(  );
	float LadderDistance_dyn(  ) const;
	float LadderLateralMultiplier_dyn(  ) const;
	unsigned int LadderMask_dyn(  ) const;
	bool LadderMove_dyn(  );
	void OnJump_dyn( float fImpulse );
	bool OnLadder_dyn( trace_t &trace );
	void OnLand_dyn( float fVelocity );
	void PlayerMove_dyn(  );
	unsigned int PlayerSolidMask_dyn( bool brushOnly = false, CPlayerMoveCore *testPlayer = nullptr ) const;
	void ReduceTimers_dyn(  );
	void WalkMove_dyn(  );

protected:
	const GameMovementServices &m_Services;
	const MoveConVars &cv;

	// The side's globals, trace interface and move helper, read when used: the side sets them
	// up after this object is constructed.
	struct GlobalsRef
	{
		const GameMovementServices &s;
		CGlobalVarsBase *operator->() const { return s.Globals(); }
	} gpGlobals{ m_Services };
	struct EngineTraceRef
	{
		const GameMovementServices &s;
		IEngineTrace *operator->() const { return s.EngineTrace(); }
		explicit operator bool() const { return s.EngineTrace() != nullptr; }
	} enginetrace{ m_Services };
	IMoveHelper *MoveHelper() const { return m_Services.MoveHelper(); }
	const CViewVectors *ViewVectors() const { return m_Services.ViewVectors(); }
	CEntityCore *TraceEntity( const CGameTrace &tr ) const { return m_Services.TraceEntity( tr ); }

	// Input/Output for this movement
	CMoveData		*mv;
	
	int				m_nOldWaterLevel;
	float			m_flWaterEntryTime;
	int				m_nOnLadder;

	Vector			m_vecForward;
	Vector			m_vecRight;
	Vector			m_vecUp;

	// Does most of the player movement logic.
	// Returns with origin, angles, and velocity modified in place.
	// were contacted during the move.
	void	PlayerMove(	void );

	// Set ground data, etc.
	void			FinishMove( void );

	float	CalcRoll( const QAngle &angles, const Vector &velocity, float rollangle, float rollspeed );

	// helper function for decaying punch angles over time with exponential and linear terms
	void			DecayAngles(  QAngle& v, float fExp, float fLin, float dT );

	void	DecayViewPunchAngle( void );

	void	CheckWaterJump(void );

	void	WaterMove( void );

	void	WaterJump( void );

	// Handles both ground friction and water friction
	void	Friction( void );

	void	AirAccelerate( Vector& wishdir, float wishspeed, float accel );

	void	AirMove( void );
	
	bool	CanAccelerate();
	void	Accelerate( Vector& wishdir, float wishspeed, float accel);

	// Only used by players.  Moves along the ground when player is a MOVETYPE_WALK.
	void	WalkMove( void );

	// Try to keep a walking player on the ground when running down slopes etc
	void	StayOnGround( void );

	// Handle MOVETYPE_WALK.
	void	FullWalkMove();

	// allow overridden versions to respond to jumping
	void	OnJump( float fImpulse ) {}
	void	OnLand( float fVelocity ) {}

	// Implement this if you want to know when the player collides during OnPlayerMove
	void	OnTryPlayerMoveCollision( trace_t &tr ) {}

	const Vector&	GetPlayerMins( void ) const; // uses local player
	const Vector&	GetPlayerMaxs( void ) const; // uses local player

	typedef enum
	{
		GROUND = 0,
		STUCK,
		LADDER,
		LADDER_WEDGE
	} IntervalType_t;

	int		GetCheckInterval( IntervalType_t type );

	// Useful for things that happen periodically. This lets things happen on the specified interval, but
	// spaces the events onto different frames for different players so they don't all hit their spikes
	// simultaneously.
	bool			CheckInterval( IntervalType_t type );

	// Decompoosed gravity
	void	StartGravity( void );
	void	FinishGravity( void );

	// Apply normal ( undecomposed ) gravity
	void	AddGravity( void );

	// Handle movement in noclip mode.
	void			FullNoClipMove( float factor, float maxacceleration );

	// Returns true if he started a jump (ie: should he play the jump animation)?
	bool	CheckJumpButton( void );	// Overridden by each game.

	// Dead player flying through air., e.g.
	void    FullTossMove( void );
	
	// Player is a Observer chasing another player
	void			FullObserverMove( void );

	// Handle movement when in MOVETYPE_LADDER mode.
	void	FullLadderMove();

	// The basic solid body movement clip that slides along multiple planes
	int		TryPlayerMove( Vector *pFirstDest=nullptr, trace_t *pFirstTrace=nullptr );
	
	bool	LadderMove( void );
	bool	OnLadder( trace_t &trace );
	float	LadderDistance( void ) const { return 2.0f; }	///< Returns the distance a player can be from a ladder and still attach to it
	unsigned int LadderMask( void ) const { return MASK_PLAYERSOLID; }
	float	ClimbSpeed( void ) const { return MAX_CLIMB_SPEED; }
	float	LadderLateralMultiplier( void ) const { return 1.0f; }

	// special case code when starting the Ladder MoveType
	void OnStartMoveTypeLadder( void );

	// See if the player has a bogus velocity value.
	void			CheckVelocity( void );

	// Does not change the entities velocity at all
	void			PushEntity( Vector& push, trace_t *pTrace );

	// Slide off of the impacting object
	// returns the blocked flags:
	// 0x01 == floor
	// 0x02 == step / wall
	int		ClipVelocity( Vector& in, Vector& normal, Vector& out, float overbounce );

	// If pmove.origin is in a solid position,
	// try nudging slightly on all axis to
	// allow for the cut precision of the net coordinates
	int				CheckStuck( void );
	
	// Check if the point is in water.
	// Sets refWaterLevel and refWaterType appropriately.
	// If in water, applies current to baseVelocity, and returns true.
	bool	CheckWater( void );
	void	GetWaterCheckPosition( int waterLevel, Vector *pos );

	// Determine if player is in water, on ground, etc.
	void CategorizePosition( void );

	void	CheckParameters( void );

	void	ReduceTimers( void );

	void	CheckFalling( void );

	void	PlayerRoughLandingEffects( float fvol );

	void			PlayerWaterSounds( void );

	void ResetGetWaterContentsForPointCache();
	int GetWaterContentsForPointCached( const Vector &point, int slot );

	// Ducking
	void	Duck( void );
	void	HandleDuckingSpeedCrop();
	void	FinishUnDuck( void );
	void	FinishDuck( void );
	bool	CanUnduck();
	void	UpdateDuckJumpEyeOffset( void );
	bool	CanUnDuckJump( trace_t &trace );
	void	StartUnDuckJump( void );
	void	FinishUnDuckJump( trace_t &trace );
	void	SetDuckedEyeOffset( float duckFraction );
	void	FixPlayerCrouchStuck( bool moveup );

	float			SplineFraction( float value, float scale );

	void	CategorizeGroundSurface( trace_t &pm );

	bool	InWater( void );

	// Commander view movement
	void			IsometricMove( void );

	// Traces the player bbox as it is swept from start to end
	CBaseHandle		TestPlayerPosition( const Vector& pos, int collisionGroup, trace_t& pm );

	// Checks to see if we should actually jump 
	void			PlaySwimSound();

	bool			IsDead( void ) const;

	// Figures out how the constraint should slow us down
	float			ComputeConstraintSpeedFactor( void );

	void	SetGroundEntity( trace_t *pm );

	void	StepMove( Vector &vecDestination, trace_t &trace );

	bool			CheckValidStandableGroundCandidate( trace_t &pm, float flStandableZ );

protected:
	TraceFilterView LockTraceFilter( int collisionGroup );
	void UnlockTraceFilter( TraceFilterView &pFilter );

	// Performs the collision resolution for fliers.
	void			PerformFlyCollisionResolution( trace_t &pm, Vector &move );

	bool	GameHasLadders() const;

	enum
	{
		// eyes, waist, feet points (since they are all deterministic
		MAX_PC_CACHE_SLOTS = 3,
	};

	// Cache used to remove redundant calls to GetPointContents() for water.
	int m_CachedGetPointContents[ MAX_PLAYERS ][ MAX_PC_CACHE_SLOTS ];
	Vector m_CachedGetPointContentsPoint[ MAX_PLAYERS ][ MAX_PC_CACHE_SLOTS ];	

//private:
	int				m_iSpeedCropped;

	bool			m_bProcessingMovement;
	bool			m_bInStuckTest;

	float			m_flStuckCheckTime[MAX_PLAYERS+1][2]; // Last time we did a full test

	// special function for teleport-with-duck for episodic
	ITraceListData	*m_pTraceListData;

	int				m_nTraceCount;
};
}
