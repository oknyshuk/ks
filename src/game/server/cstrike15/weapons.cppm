// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2011 Valve Corporation
// Copyright (c) Valve Corporation

module;
#include "eiface.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "server_class.h"
#include "../predictable_entity.h"
#include "bspfile.h"
#include "const.h"
#include "edict.h"
#include "engine/IEngineTrace.h"
#include "igameevents.h"
#include "usermessages_schema.h"
#include "cs_gamerules.h"
#include "declare_class.h"
#include "reflect.h"
#include "csgo_limits.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "../ai_criteria.h"
#include "coordsize.h"
#include "string_t.h"
#include "datamap.h"
#include "csgo_playeranimstate.h"
// headers the original (pre-split) context of these declarations included
#include <stddef.h>
#include "animation.h"
#include "bone_setup.h"
#include "vscript/ivscript.h"
#include "baseentity.h"
#include "vscript_game.h"
#include "gamestringpool.h"
#include "vphysics/constraints.h"
#include "props_shared.h"
#include "bone_accessor.h"
#include "vcollide_parse.h"
#include "materialsystem/imaterial.h"

module ks.server:cstrike15.weapons;

import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.tier1.createinterface;
import ks.core.wchartypes;
import ks.core.platform;
import ks.core.types;
import ks.game.cstrike15.cstrike15_gcconstants;
import ks.tier1.convar;
import ks.tier1.keyvalues;
import ks.tier1.playerid;
import ks.tier1.strtools;
import ks.game.igamemovement;
import ks.core.threadtools;
import ks.game.cstrike15.cs_player_rank_shared;
import ks.game.iplayeranimstate;
import ks.tier1.icvar;
import ks.tier1.map_ops;
import ks.game.ai_activity;
import :animating;
import :combat_character;
import :core_types;
import :econ.econ_item_schema_minimal;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :nav;
import :player;
import :shared_defs;
import :weapon_info;

using namespace ::ks::reflect;



class CBaseCSGrenadeProjectile : public CBaseGrenade
{
	[[no_unique_address]] ks::kind_stamp< CBaseCSGrenadeProjectile > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BaseCSGrenadeProjectile" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CBaseCSGrenadeProjectile, CBaseGrenade );
	DECLARE_NETWORKCLASS(); 

	 void Spawn_Impl();
	//virtual bool	IsGrenadeProjectile( void ) { return true; };

public:

	// This gets sent to the client and placed in the client's interpolation history
	// so the projectile starts out moving right off the bat.
	[[= ks::reflect::Net{ .bits = 20, .low = -3000, .high = 3000, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vInitialVelocity{ this };
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_nBounces{ this };

	DECLARE_DATADESC();

	CBaseCSGrenadeProjectile() : m_pWeaponInfo(nullptr) {}
	 void PostConstructor_Impl( const char *className );
	~CBaseCSGrenadeProjectile();

	 void Precache_Impl();

	 int				UpdateTransmitState_Impl();
	 int				ShouldTransmit_Impl( const CCheckTransmitInfo *pInfo );

	//Constants for all CS Grenades
	static inline float GetGrenadeGravity() { return 0.4f; }
	static inline const float GetGrenadeFriction() { return 0.2f; }
	static inline const float GetGrenadeElasticity() { return 0.45f; }

	//Think function to emit danger sounds for the AI
	void DangerSoundThink( void );

	void OnBounced( void );
	void OnBounced_Impl( void ) {}
	
	float GetShakeAmplitude_Impl( void ) { return 0.0f; }
	 void Splash_Impl();

	GrenadeType_t GetGrenadeType_Impl( void ) { return GRENADE_TYPE_EXPLOSIVE; }

	// Specify what velocity we want the grenade to have on the client immediately.
	// Without this, the entity wouldn't have an interpolation history initially, so it would
	// sit still until it had gotten a few updates from the server.
	void SetupInitialTransmittedGrenadeVelocity( const Vector &velocity );

    // [jpaquin] give grenade projectiles a link back to the type
	// of weapon they are
	const CCSWeaponInfo *m_pWeaponInfo;

	EHANDLE m_lastHitPlayer;

	void DetonateOnNextThink( void ) { m_flDetonateTime = 0.0f; }

	 unsigned int PhysicsSolidMaskForEntity_Impl( void ) const;

protected:

	//Set the time to detonate ( now + timer )
	void SetDetonateTimerLength( float timer );

private:	
	
	//Custom collision to allow for constant elasticity on hit surfaces
	public:  void ResolveFlyCollisionCustom_Impl( trace_t &trace, Vector &vecVelocity );
	private:
	
	float m_flDetonateTime;

};


extern ConVar weapon_recoil_decay1;

extern ConVar weapon_recoil_decay2_exp;

extern ConVar weapon_recoil_decay2_lin;

extern ConVar weapon_recoil_vel_decay;

extern ConVar weapon_recoil_extra;

extern ConVar weapon_recoil_scale;

extern ConVar weapon_recoil_scale_motion_controller;








inline constexpr auto GRENADE_UNDERHAND_THRESHOLD = 0.33f;

class CBaseCSGrenade : public CWeaponCSBase
{
	[[no_unique_address]] ks::kind_stamp< CBaseCSGrenade > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CBaseCSGrenade();
private:
	[[= ks::reflect::NetTable{ .name = "DT_BaseCSGrenade" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CBaseCSGrenade, CWeaponCSBase );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

	CBaseCSGrenade();

	 void	Precache_Impl();

	bool			Deploy_Impl();
	bool			Holster_Impl( CBaseCombatWeapon *pSwitchingTo );

	void			PrimaryAttack_Impl();
	void			SecondaryAttack_Impl();

	bool			Reload_Impl();

	void	ItemPostFrame_Impl();
	void	ItemPreFrame_Impl();
	
	void OnPickedUp_Impl( CBaseCombatCharacter *pNewOwner );

	void			DecrementAmmo( CBaseCombatCharacter *pOwner );
	void StartGrenadeThrow();
	void ThrowGrenade();
	void DropGrenade();

	bool IsPinPulled() const;
	bool IsBeingThrown() const { return m_fThrowTime > 0; }

	bool IsLoopingSoundPlaying( void ) { return m_bLoopingSoundPlaying; }
	void SetLoopingSoundPlaying( bool bPlaying ) { m_bLoopingSoundPlaying = bPlaying; }

	// true if grenade has been thrown or dropped
	bool			GetIsThrown( void ) { return !m_bIsHeldByPlayer; }

	bool			IsThrownUnderhand( void ) { return (m_flThrowStrength <= GRENADE_UNDERHAND_THRESHOLD); }
	float			GetThrownStrength( void ) { return m_flThrowStrength; }
	float			ApproachThrownStrength( void );

	bool HasEmittedProjectile( void ) const { return m_bHasEmittedProjectile; }
	bool m_bHasEmittedProjectile;

	bool AllowsAutoSwitchFrom_Impl( void ) const;

	int		CapabilitiesGet_Impl();
	
	// Each derived grenade class implements this.
	void EmitGrenade( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer, const CCSWeaponInfo& weaponInfo );
	void EmitGrenade_Impl( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer, const CCSWeaponInfo& weaponInfo );

protected:
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< bool > m_bRedraw{ this };	// Draw the weapon again after throwing a grenade
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsHeldByPlayer{ this };	// is true when held by player, false when it's been thrown or dropped
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< bool > m_bPinPulled{ this };	// Set to true when the pin has been pulled but the grenade hasn't been thrown yet.
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_fThrowTime{ this }; // the time at which the grenade will be thrown.  If this value is 0 then the time hasn't been set yet.

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bLoopingSoundPlaying{ this };	// Set to true when the grenade is playing a looping sound
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_flThrowStrength{ this };
private:
	CBaseCSGrenade( const CBaseCSGrenade & ) {}

	float m_flThrowStrengthClientSmooth;
};






// Purpose: base class for belt items, eg pills and adrenaline

class CWeaponBaseItem : public CWeaponCSBase
{
	[[no_unique_address]] ks::kind_stamp< CWeaponBaseItem > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CWeaponBaseItem();
private:
	[[= ks::reflect::NetTable{ .name = "DT_WeaponBaseItem" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CWeaponBaseItem, CWeaponCSBase );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

	CWeaponBaseItem();

	bool HasPrimaryAmmo_Impl( void );				// Returns true if weapon has ammo
	bool CanBeSelected_Impl( void );

	 void Spawn_Impl( void );

	void PrimaryAttack_Impl( void );					// do "+ATTACK"
	void SecondaryAttack_Impl( void );				// do "+ATTACK2"
//	virtual bool OnHit( trace_t &trace, const Vector &swingVector, bool firstTime );	// deals damage and plays hit effects.  returns true if this hit stops the swing.

	bool			Reload_Impl();

	void ItemPostFrame_Impl( void );					// called each frame by the player PostThink
//	virtual bool CanExtendHelpingHand( void ) const;
	bool CanFidget( void );

	bool Deploy_Impl( void );
	bool Holster_Impl( CBaseCombatWeapon *pSwitchingTo = nullptr );

	void WeaponIdle_Impl( void );					// called when no buttons pressed

	bool SendWeaponAnim_Impl( int iActivity );
//	virtual Activity GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity ) { return ACT_DEPLOY_GREN; }

	bool CanUseOnSelf( CCSPlayer *pPlayer );
	bool CanUseOnSelf_Impl( CCSPlayer *pPlayer ) { return true; }
	void OnStartUse( CCSPlayer *pPlayer );
	void OnStartUse_Impl( CCSPlayer *pPlayer ) {}

	float GetUseTimerDuration( void );
	float GetUseTimerDuration_Impl( void );

	void CompleteUse( CCSPlayer *pPlayer );
	void CompleteUse_Impl( CCSPlayer *pPlayer ) {}

private:
	CWeaponBaseItem( const CWeaponBaseItem & ) {}

	ks::net::embedded< CountdownTimer > m_UseTimer{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< bool > m_bRedraw{ this };	// Draw the weapon again after throwing a grenade

};










inline constexpr auto NUM_BEEPS = 7;

	// ------------------------------------------------------------------------------------------ //
	// CPlantedC4 class.
	// ------------------------------------------------------------------------------------------ //

	class CPlantedC4 : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CPlantedC4 > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_PlantedC4" } ]]
	static constexpr bool ks_class = true;

	public:
		DECLARE_CLASS( CPlantedC4, CBaseAnimating );
		DECLARE_DATADESC();
		DECLARE_SERVERCLASS();

		DECLARE_PREDICTABLE();

		CPlantedC4();
		~CPlantedC4();

		 void Spawn_Impl();

		 int  UpdateTransmitState_Impl();
		 void SetTransmit_Impl( CCheckTransmitInfo *pInfo, bool bAlways );
		 int  ShouldTransmit_Impl( const CCheckTransmitInfo *pInfo );

		static CPlantedC4* ShootSatchelCharge( CCSPlayer *pevOwner, Vector vecStart, QAngle vecAngles );
		 void Precache_Impl();
		
		// Set these flags so CTs can use the C4 to disarm it.
		 int	ObjectCaps_Impl() { return BaseClass::ObjectCaps_Impl() | (FCAP_CONTINUOUS_USE | FCAP_ONOFF_USE); }

		void SetBombSiteIndex( int iIndex ){ m_iBombSiteIndex = iIndex;	}

		inline bool IsBombActive( void ) { return m_bBombTicking; }

		CCSPlayer* GetPlanter( void ) { return m_pPlanter; }
		void SetPlanter( CCSPlayer* player ) { m_pPlanter = player; }

		CCSPlayer* GetDefuser( void ) { return m_pBombDefuser; }

		void SetPlantedAfterPickup( bool plantedAfterPickup ) { m_bPlantedAfterPickup = plantedAfterPickup; }

	public:

		[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bBombTicking{ this };
		[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flC4Blow{ this };

		[[= ks::reflect::Key{ .name = "OnBombDefused" } ]] COutputEvent m_OnBombDefused; 
		[[= ks::reflect::Key{ .name = "OnBombBeginDefuse" } ]] COutputEvent m_OnBombBeginDefuse; 
		[[= ks::reflect::Key{ .name = "OnBombDefuseAborted" } ]] COutputEvent m_OnBombDefuseAborted;

	protected:
		public:
	void Init( CCSPlayer *pevOwner, Vector vecStart, QAngle vecAngles, bool	bTrainingPlacedByPlayer );
	void Init_Impl( CCSPlayer *pevOwner, Vector vecStart, QAngle vecAngles, bool	bTrainingPlacedByPlayer );
protected:
		// used for the training map where the map spawns the bomb and sets the timer manually
		public:
	void ActivateSetTimerLength( float flTimerLength );
protected:

		void C4Think();

		bool			m_bTrainingPlacedByPlayer;
		bool			m_bHasExploded;

	private:
		
		// This becomes the think function when the timer has expired and it is about to explode.
		void DetonateThink();
		public:
	void Explode( trace_t *pTrace, int bitsDamageType );
	void Explode_Impl( trace_t *pTrace, int bitsDamageType );
private:

		public: void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	private:

		// Replicate timer length to the client for effects
		[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flTimerLength{ this };

		// Info for defusing.
		bool			m_bBeingDefused;
		CHandle<CCSPlayer> m_pBombDefuser;
		float			m_fLastDefuseTime;
		int				m_iBombSiteIndex;

		[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flDefuseLength{ this };		//How long does the defuse take? Depends on if a defuser was used
		[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flDefuseCountDown{ this };	//What time does the defuse complete?
		[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bBombDefused{ this }; 
		[[= ks::reflect::Net{} ]] ks::net::var< CHandle<CCSPlayer> > m_hBombDefuser{ this };

		// Control panel
		void GetControlPanelInfo( int nPanelIndex, const char *&pPanelName );
		void GetControlPanelClassName( int nPanelIndex, const char *&pPanelName );
		void SpawnControlPanels( void );
		void RemoveControlPanels( void );

		int m_iProgressBarTime;
		bool m_bVoiceAlertFired;

		// [tj] We need to store who planted the bomb so we can track who deserves credits for the kills
		CHandle<CCSPlayer>  m_pPlanter;

		// [tj] We need to know if this was planted by a player who recovered the bomb
		bool m_bPlantedAfterPickup;
	};

	// ------------------------------------------------------------------------------------------ //
	// CPlantedC4 class.
	// ------------------------------------------------------------------------------------------ //

	class CPlantedC4Training : public CPlantedC4
	{
	[[no_unique_address]] ks::kind_stamp< CPlantedC4Training > m_kindStamp{ this };
	public:
		DECLARE_CLASS( CPlantedC4Training, CPlantedC4 );
		DECLARE_DATADESC();

		//DECLARE_SERVERCLASS();

		DECLARE_PREDICTABLE();

		//CPlantedC4Training();
		//virtual ~CPlantedC4Training();
		[[= ks::reflect::Input{ .name = "ActivateSetTimerLength", .type = FIELD_FLOAT } ]] void	InputActivateSetTimerLength( inputdata_t &inputdata );

		[[= ks::reflect::Key{ .name = "OnBombExploded" } ]] COutputEvent m_OnBombExploded;	//Fired when the bomb explodes

	protected:public:
	
		//virtual void Init( CCSPlayer *pevOwner, Vector vecStart, QAngle vecAngles );
		void Explode_Impl( trace_t *pTrace, int bitsDamageType );
protected:
	};

	extern std::vector< CPlantedC4* > g_PlantedC4s;

inline constexpr const char *WEAPON_C4_CLASSNAME = "weapon_c4";

inline constexpr const char *PLANTED_C4_CLASSNAME = "planted_c4";

inline constexpr const char *PLANTED_C4TRAINING_CLASSNAME = "planted_c4_training";

class CC4 : public CWeaponCSBase
{
	[[no_unique_address]] ks::kind_stamp< CC4 > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_WeaponC4" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CC4, CWeaponCSBase );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	
	CC4();
	~CC4();
	
	 void Spawn_Impl();

	void ItemPostFrame_Impl();
	void WeaponReset_Impl( void );
	void PrimaryAttack_Impl();
	void WeaponIdle_Impl();
	void UpdateShieldState_Impl( void );
	float GetMaxSpeed_Impl() const;

	CSWeaponID GetCSWeaponID_Impl( void ) const		{ return WEAPON_C4; }

	bool			Deploy_Impl( void );								// returns true is deploy was successful
	bool			Holster_Impl( CBaseCombatWeapon *pSwitchingTo = nullptr );

		 void Precache_Impl();
		 int  UpdateTransmitState_Impl();
		 int  ShouldTransmit_Impl( const CCheckTransmitInfo *pInfo );
		void GetControlPanelInfo_Impl( int nPanelIndex, const char *&pPanelName );
		 unsigned int PhysicsSolidMaskForEntity_Impl( void ) const;

		bool ShouldRemoveOnRoundRestart_Impl();

        void SetDroppedFromDeath (bool droppedFromDeath) { m_bDroppedFromDeath = droppedFromDeath; }
	
		void Think_Impl( void );
		void ResetToLastValidPlayerHeldPosition();
		 void PhysicsTouchTriggers_Impl(const Vector *pPrevAbsOrigin = nullptr);

private:
		Vector m_vecLastValidPlayerHeldPosition;
public:

	void AbortBombPlant();

	void PlayArmingBeeps( void );
	void PlayPlantInitSound( void );
	void	OnPickedUp_Impl( CBaseCombatCharacter *pNewOwner );
	void	Drop_Impl( const Vector &vecVelocity );

	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< bool > m_bStartedArming{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_fArmedTime{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< bool > m_bBombPlacedAnimation{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< bool > m_bShowC4LED{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< bool > m_bIsPlantingViaUse{ this };

	bool IsRemoveable_Impl( void ) { return false; }

private:	
	bool m_bPlayedArmingBeeps[NUM_BEEPS];
	bool m_bBombPlanted;

	// [tj] we want to store if this bomb was dropped because the original owner was killed
	bool m_bDroppedFromDeath;

private:
	
	CC4( const CC4 & );
};






// This is the base class for pistols and rifles.

class CWeaponCSBaseGun : public CWeaponCSBase
{
	[[no_unique_address]] ks::kind_stamp< CWeaponCSBaseGun > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CWeaponCSBaseGun();
private:
	[[= ks::reflect::NetTable{ .name = "DT_WeaponCSBaseGun" } ]]
	static constexpr bool ks_class = true;

public:
	
	DECLARE_CLASS( CWeaponCSBaseGun, CWeaponCSBase );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	
	CWeaponCSBaseGun();

	 void Spawn_Impl();
	 void Precache_Impl();

	void PrimaryAttack_Impl();
	void SecondaryAttack_Impl();
	bool Reload_Impl();
	void WeaponIdle_Impl();
	bool Holster_Impl( CBaseCombatWeapon *pSwitchingTo );
	void Drop_Impl( const Vector &vecVelocity );
	bool Deploy_Impl();

	// Derived classes call this to fire a bullet.
	bool CSBaseGunFire( float flCycleTime, CSWeaponMode weaponMode );

	void BurstFireRemaining( void );

	// Usually plays the shot sound. Guns with silencers can play different sounds.
	void DoFireEffects();
	void ItemPostFrame_Impl();
	void ItemBusyFrame_Impl( void );

	float GetFOVForAccuracy( void );

	void SetWeaponInfo( const CCSWeaponInfo* pWeaponInfo )	{ m_pWeaponInfo = pWeaponInfo; }

	// Get CS-specific weapon data.
	CCSWeaponInfo const	&GetCSWpnData_Impl() const;
	int GetCSZoomLevel_Impl() {return m_zoomLevel; }

	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_zoomLevel{ this };

	bool HasZoom_Impl( void );
	bool IsZoomed_Impl( void ) const;

	bool WeaponHasBurst_Impl( void ) const { return GetCSWpnData().HasBurstMode( GetEconItemView() ); }
	bool IsInBurstMode() const;
    //lwss - added some more that were missing
    float GetBurstModeTimeBetweenShots_Impl()  { return GetCSWpnData().GetBurstModeTimeBetweenShots( GetEconItemView() ); }
    float GetBurstModeCycleTime_Impl() { return GetCSWpnData().GetBurstModeCycleTime( GetEconItemView() ); }
    float GetZoomedCycleTime_Impl() { return GetCSWpnData().GetZoomedCycleTime( GetEconItemView() ); }
    //lwss end

	bool IsFullAuto_Impl() const;

	bool IsRevolver_Impl( void ) const { return GetCSWpnData().IsRevolver( GetEconItemView() ); }
	bool DoesUnzoomAfterShot( void ) const { return GetCSWpnData().DoesUnzoomAfterShot( GetEconItemView() ); }

	bool SendWeaponAnim_Impl( int iActivity );

	[[= ks::reflect::Net{ .bits = -1 } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iBurstShotsRemaining{ this };	
	[[= ks::reflect::Pred{ .flags = 0 } ]] float	m_fNextBurstShot;			// time to shoot the next bullet in burst fire mode

	Activity GetDeployActivity_Impl( void );

	const char		*GetWorldModel_Impl( void ) const;

private:

	const CCSWeaponInfo*	m_pWeaponInfo;

	CWeaponCSBaseGun( const CWeaponCSBaseGun & );

	int m_silencedModelIndex;
	bool m_inPrecache;

};





//-----------------------------------------------------------------------------
// Decoy grenades
//-----------------------------------------------------------------------------
class CDecoyGrenade : public CBaseCSGrenade
{
	[[no_unique_address]] ks::kind_stamp< CDecoyGrenade > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_DecoyGrenade" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CDecoyGrenade, CBaseCSGrenade );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

	CDecoyGrenade() {}

	CSWeaponID GetCSWeaponID_Impl( void ) const { return WEAPON_DECOY; }

	void EmitGrenade_Impl( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer, const CCSWeaponInfo& weaponInfo );

private:
	CDecoyGrenade( const CDecoyGrenade& );
};





//-----------------------------------------------------------------------------
// Fragmentation grenades
//-----------------------------------------------------------------------------
class CFlashbang : public CBaseCSGrenade
{
	[[no_unique_address]] ks::kind_stamp< CFlashbang > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_Flashbang" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFlashbang, CBaseCSGrenade );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

	CFlashbang() {}

	CSWeaponID GetCSWeaponID_Impl( void ) const		{ return WEAPON_FLASHBANG; }

		void EmitGrenade_Impl( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer, const CCSWeaponInfo& weaponInfo );

	CFlashbang( const CFlashbang & ) {}
};





//-----------------------------------------------------------------------------
// Fragmentation grenades
//-----------------------------------------------------------------------------
class CHEGrenade : public CBaseCSGrenade
{
	[[no_unique_address]] ks::kind_stamp< CHEGrenade > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_HEGrenade" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CHEGrenade, CBaseCSGrenade );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

	CHEGrenade() {}

	CSWeaponID GetCSWeaponID_Impl( void ) const		{ return WEAPON_HEGRENADE; }

	void EmitGrenade_Impl( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer, const CCSWeaponInfo& weaponInfo );
	
	CHEGrenade( const CHEGrenade & ) {}
};





// ----------------------------------------------------------------------------- //
// CKnife class definition.
// ----------------------------------------------------------------------------- //

class CKnife : public CWeaponCSBase
{
	[[no_unique_address]] ks::kind_stamp< CKnife > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_WeaponKnife" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CKnife, CWeaponCSBase );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

	CKnife();

	// We say yes to this so the weapon system lets us switch to it.
	bool HasPrimaryAmmo_Impl();
	bool CanBeSelected_Impl();
	
	 void Precache_Impl();

	void Spawn_Impl();
	bool SwingOrStab( CSWeaponMode weaponMode );
	void PrimaryAttack_Impl();
	void SecondaryAttack_Impl();
	void WeaponAnimation( int iAnimation );

	bool Deploy_Impl();

	bool CanDrop();

	void WeaponIdle_Impl();

	CSWeaponID GetCSWeaponID_Impl( void ) const		{ return WEAPON_KNIFE; }

private:
	CKnife( const CKnife & ) {}

	bool m_swingLeft;

};

class CKnifeGG : public CKnife
{
	[[no_unique_address]] ks::kind_stamp< CKnifeGG > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_WeaponKnifeGG" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CKnifeGG, CKnife );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

	CSWeaponID GetCSWeaponID_Impl( void ) const		{ return WEAPON_KNIFE_GG; }
};





//-----------------------------------------------------------------------------
// Molotov grenades
//-----------------------------------------------------------------------------
class CMolotovGrenade : public CBaseCSGrenade
{
	[[no_unique_address]] ks::kind_stamp< CMolotovGrenade > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_MolotovGrenade" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CMolotovGrenade, CBaseCSGrenade );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

	CMolotovGrenade() {}

	CSWeaponID GetCSWeaponID_Impl( void ) const		{ return WEAPON_MOLOTOV; }

	void 	EmitGrenade_Impl( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer, const CCSWeaponInfo& weaponInfo );
	 void 	Precache_Impl( void );

	void	Drop_Impl( const Vector& vecVelocity );

private:
	CMolotovGrenade( const CMolotovGrenade& );

private:
};

//-----------------------------------------------------------------------------
// Incendiary grenades
//-----------------------------------------------------------------------------
class CIncendiaryGrenade : public CMolotovGrenade
{
	[[no_unique_address]] ks::kind_stamp< CIncendiaryGrenade > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_IncendiaryGrenade" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CIncendiaryGrenade, CMolotovGrenade );
	DECLARE_NETWORKCLASS();
	//DECLARE_PREDICTABLE();

	CIncendiaryGrenade() {}

	CSWeaponID GetCSWeaponID_Impl( void ) const		{ return WEAPON_INCGRENADE; }

	//DECLARE_DATADESC();

	void	EmitGrenade_Impl( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer, const CCSWeaponInfo& weaponInfo );
	 void 	Precache_Impl( void );

private:
	CIncendiaryGrenade( const CIncendiaryGrenade& );

	
};





//-----------------------------------------------------------------------------
// SensorGrenade grenades
//-----------------------------------------------------------------------------
class CSensorGrenade : public CBaseCSGrenade
{
	[[no_unique_address]] ks::kind_stamp< CSensorGrenade > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_SensorGrenade" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CSensorGrenade, CBaseCSGrenade );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

	CSensorGrenade() {}

	CSWeaponID GetCSWeaponID_Impl( void ) const { return WEAPON_TAGRENADE; }

	void EmitGrenade_Impl( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer, const CCSWeaponInfo& weaponInfo );
	void ShotDetonate( CBasePlayer *pPlayer, const CCSWeaponInfo& weaponInfo );

private:
	CSensorGrenade( const CSensorGrenade& );
};





//-----------------------------------------------------------------------------
// Smoke grenades
//-----------------------------------------------------------------------------
class CSmokeGrenade : public CBaseCSGrenade
{
	[[no_unique_address]] ks::kind_stamp< CSmokeGrenade > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_SmokeGrenade" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CSmokeGrenade, CBaseCSGrenade );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

	CSmokeGrenade() {}

	CSWeaponID GetCSWeaponID_Impl( void ) const { return WEAPON_SMOKEGRENADE; }

	void EmitGrenade_Impl( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer, const CCSWeaponInfo& weaponInfo );

	CSmokeGrenade( const CSmokeGrenade & ) {}
};





class CHEGrenadeProjectile : public CBaseCSGrenadeProjectile
{
	[[no_unique_address]] ks::kind_stamp< CHEGrenadeProjectile > m_kindStamp{ this };
public:
	DECLARE_CLASS( CHEGrenadeProjectile, CBaseCSGrenadeProjectile );

	DECLARE_DATADESC();

// Overrides.
public:
	CHEGrenadeProjectile() {}

	 void Spawn_Impl();
	 void Precache_Impl();
	void BounceSound_Impl( void );
	void Detonate_Impl();
	const char *GetParticleSystemName_Impl( int pointContents, surfacedata_t *pdata );

	GrenadeType_t GetGrenadeType_Impl( void ) { return GRENADE_TYPE_EXPLOSIVE; }

// Grenade stuff.
public:

	static CHEGrenadeProjectile* Create( 
		const Vector &position, 
		const QAngle &angles, 
		const Vector &velocity, 
		const AngularImpulse &angVelocity, 
		CBaseCombatCharacter *pOwner, 
		const CCSWeaponInfo& weaponInfo,
		float timer );

	void SetTimer( float timer );

	[[= ks::reflect::Input{ .name = "InitializeSpawnFromWorld", .type = FIELD_VOID } ]] void	InitializeSpawnFromWorld( inputdata_t &inputdata );

private:
	float m_flDetonateTime;
};




class CItem_Healthshot : public CWeaponBaseItem
{
	[[no_unique_address]] ks::kind_stamp< CItem_Healthshot > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_Item_Healthshot" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CItem_Healthshot, CWeaponBaseItem );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

// #ifndef CLIENT_DLL
// 	DECLARE_DATADESC();
// #endif

	CItem_Healthshot() 	{}

	 void	Precache_Impl( void );

	bool	CanPrimaryAttack_Impl( void );

	CSWeaponID GetCSWeaponID_Impl( void ) const		{ return WEAPON_HEALTHSHOT; }

	void DropHealthshot( void );
	// CBaseBeltItem
	bool CanUseOnSelf_Impl( CCSPlayer *pPlayer );
	void OnStartUse_Impl( CCSPlayer *pPlayer );
	float GetUseTimerDuration_Impl( void );
	void WeaponIdle_Impl();

	void CompleteUse_Impl( CCSPlayer *pPlayer );

private:
	CItem_Healthshot( const CItem_Healthshot & ) {}
};




class CMolotovProjectile : public CBaseCSGrenadeProjectile
{
	[[no_unique_address]] ks::kind_stamp< CMolotovProjectile > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CMolotovProjectile();
	~CMolotovProjectile();
private:
	[[= ks::reflect::NetTable{ .name = "DT_MolotovProjectile" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CMolotovProjectile, CBaseCSGrenadeProjectile );
	DECLARE_NETWORKCLASS();
	DECLARE_DATADESC();

// Overrides.
public:
	 void Spawn_Impl( void );
	 void Precache_Impl( void );

	void BounceTouch( CBaseEntity *other );
	void BounceSound_Impl( void );

	void Detonate_Impl( void );

//	virtual int GetDamageType( void ) const { return DMG_BURN; }
	GrenadeType_t GetGrenadeType_Impl( void ) { return GRENADE_TYPE_FIRE; }

	void SetIsIncGrenade( bool bIsIncGrenade ) { m_bIsIncGrenade = bIsIncGrenade; }

// Grenade stuff.
public:

	static CMolotovProjectile* Create( 
		const Vector &position, 
		const QAngle &angles, 
		const Vector &velocity, 
		const AngularImpulse &angVelocity, 
		CBaseCombatCharacter *pOwner,
		const CCSWeaponInfo& weaponInfo );

	[[= ks::reflect::Input{ .name = "InitializeSpawnFromWorld", .type = FIELD_VOID } ]] void	InitializeSpawnFromWorld( inputdata_t &inputdata );

protected:
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsIncGrenade{ this };

private:
	void DetonateThink( void );
	void SetTimer( float timer );

	IntervalTimer m_stillTimer;
	IntervalTimer m_throwDetTimer;
	float m_flDetonateTime;
};





class CSensorGrenadeProjectile : public CBaseCSGrenadeProjectile//, public CBreakableProp
{
	[[no_unique_address]] ks::kind_stamp< CSensorGrenadeProjectile > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_SensorGrenadeProjectile" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CSensorGrenadeProjectile, CBaseCSGrenadeProjectile );
	DECLARE_NETWORKCLASS();

// Overrides.
public:
	 void Spawn_Impl( void );
	 void Precache_Impl( void );
	void Detonate_Impl( void );
	void BounceTouch( CBaseEntity *other );
	void BounceSound_Impl( void );

	GrenadeType_t GetGrenadeType_Impl( void ) { return GRENADE_TYPE_SENSOR; }

// Grenade stuff.
	static CSensorGrenadeProjectile* Create( 
		const Vector &position, 
		const QAngle &angles, 
		const Vector &velocity, 
		const AngularImpulse &angVelocity, 
		CBaseCombatCharacter *pOwner,
		const CCSWeaponInfo& weaponInfo );	

private:
	void Think_Arm( void );
	void Think_Remove( void );
	void SensorThink( void );
	void SetTimer( float timer );
	void DoDetectWave( void );

	float m_fExpireTime;
	float m_fNextDetectPlayerSound;

	EHANDLE m_hDisplayGrenade;
};





class CSmokeGrenadeProjectile : public CBaseCSGrenadeProjectile
{
	[[no_unique_address]] ks::kind_stamp< CSmokeGrenadeProjectile > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CSmokeGrenadeProjectile();
	~CSmokeGrenadeProjectile();
private:
	[[= ks::reflect::NetTable{ .name = "DT_SmokeGrenadeProjectile" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CSmokeGrenadeProjectile, CBaseCSGrenadeProjectile );
	DECLARE_NETWORKCLASS();

public:
// Overrides.
public:
	 void Spawn_Impl();
	 void Precache_Impl();
	void Detonate_Impl();
	void OnBounced_Impl( void );
	void BounceSound_Impl( void );

	void Think_Detonate();
	void Think_Fade();
	void Think_Remove();

	void SmokeDetonate( void );
	void RemoveGrenadeFromLists( void );

	GrenadeType_t GetGrenadeType_Impl( void ) { return GRENADE_TYPE_SMOKE; }

	 int UpdateTransmitState_Impl() { return SetTransmitState( FL_EDICT_ALWAYS ); }

// Grenade stuff.
public:

	static CSmokeGrenadeProjectile* Create( 
		const Vector &position, 
		const QAngle &angles, 
		const Vector &velocity, 
		const AngularImpulse &angVelocity, 
		CBaseCombatCharacter *pOwner,
		const CCSWeaponInfo& weaponInfo );

	void SetTimer( float timer );

	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_nSmokeEffectTickBegin{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bDidSmokeEffect{ this };
	Vector m_vSmokeColor;
	float m_flLastBounce;
};

void TE_FireBullets( 
	int	iPlayerIndex,
	uint16 nItemDefIndex,
	const Vector &vOrigin,
	const QAngle &vAngles,
	int	iWeaponID,
	int	iMode,
	int iSeed,
	float fInaccuracy,
	float fSpread,
	float fAccuracyFishtail,
	int iSoundType,
	float flRecoilIndex
	);

void TE_PlantBomb( int iPlayerIndex, const Vector &vOrigin, PlantBombOption_t option );



// #include "tier1/utlvector.h"

inline constexpr auto CS_NUM_LEVELS = 18;

class CDecoyProjectile : public CBaseCSGrenadeProjectile
{
	[[no_unique_address]] ks::kind_stamp< CDecoyProjectile > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_DecoyProjectile" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CDecoyProjectile, CBaseCSGrenadeProjectile );
	DECLARE_NETWORKCLASS();

// Overrides.
public:
	 void Spawn_Impl( void );
	 void Precache_Impl( void );
	void Detonate_Impl( void );
	void BounceSound_Impl( void );

	GrenadeType_t GetGrenadeType_Impl( void ) { return GRENADE_TYPE_DECOY; }

// Grenade stuff.
	static CDecoyProjectile* Create( 
		const Vector &position, 
		const QAngle &angles, 
		const Vector &velocity, 
		const AngularImpulse &angVelocity, 
		CBaseCombatCharacter *pOwner,
		const CCSWeaponInfo& weaponInfo );	

private:
	void Think_Detonate( void );
	void GunfireThink( void );
	void SetTimer( float timer );

	int m_shotsRemaining;
	float m_fExpireTime;
	DecoyWeaponProfile*	m_pProfile;
	CSWeaponID	m_decoyWeaponId;
	item_definition_index_t m_decoyWeaponDefIndex;
	WeaponSound_t m_decoyWeaponSoundType;
};






class CFlashbangProjectile : public CBaseCSGrenadeProjectile
{
	[[no_unique_address]] ks::kind_stamp< CFlashbangProjectile > m_kindStamp{ this };
public:
	DECLARE_CLASS( CFlashbangProjectile, CBaseCSGrenadeProjectile );

	DECLARE_DATADESC();

// Overrides.
public:
	CFlashbangProjectile();

	 void Spawn_Impl();
	 void Precache_Impl();
	void BounceSound_Impl( void );
	void Detonate_Impl();
	
	[[= ks::reflect::Input{ .name = "SetTimer", .type = FIELD_FLOAT } ]] void	InputSetTimer( inputdata_t &inputdata );

	GrenadeType_t GetGrenadeType_Impl( void ) { return GRENADE_TYPE_FLASH; }

// Grenade stuff.
	static CFlashbangProjectile* Create( 
		const Vector &position, 
		const QAngle &angles, 
		const Vector &velocity, 
		const AngularImpulse &angVelocity, 
		CBaseCombatCharacter *pOwner,
		const CCSWeaponInfo& weaponInfo );	
	
public:
	float m_flTimeToDetonate;

	// Count of players effected by the flash
	uint8 m_numOpponentsHit; // note: opponents are considered to be anybody not on the flasher's team.
	uint8 m_numTeammatesHit;
};





