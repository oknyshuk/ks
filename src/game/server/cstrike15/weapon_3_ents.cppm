// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "eiface.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "../ai_criteria.h"
#include "../predictable_entity.h"
#include "../reflect_sendtable.h"
#include "../util.h"
#include "tier2/resourceprecacher.h"
#include "declare_class.h"
module ks.server:cstrike15.weapon_3_ents;

import ks.tier1.closed_set;
import ks.core.types;
import ks.game.iplayeranimstate;
import ks.platform;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.game.ai_activity;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.math.compressed_vector;
import ks.math.vector;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
import :cstrike15.Effects.chicken;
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

// The entity classes of weapon_3.cpp (their members are defined there), visible to :entity_kinds.

class CWeaponM3 : public CWeaponCSBase
{
	[[no_unique_address]] ks::kind_stamp< CWeaponM3 > m_kindStamp{ this };
public:
	~CWeaponM3();
private:
	[[= ks::reflect::NetTable{ .name = "DT_WeaponM3" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CWeaponM3, CWeaponCSBase );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	
	CWeaponM3();

	void PrimaryAttack_Impl();
	bool Reload_Impl();
	void WeaponIdle_Impl();

	CSWeaponID GetCSWeaponID_Impl( void ) const		{ return WEAPON_M3; }

	int GetShotgunReloadState_Impl( void ) { return m_reloadState; }

private:

	CWeaponM3( const CWeaponM3 & );

	float m_flPumpTime;
	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_reloadState{ this };

};

class CWeaponNOVA : public CWeaponCSBase
{
	[[no_unique_address]] ks::kind_stamp< CWeaponNOVA > m_kindStamp{ this };
public:
	~CWeaponNOVA();
private:
	[[= ks::reflect::NetTable{ .name = "DT_WeaponNOVA" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CWeaponNOVA, CWeaponCSBase );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	
	CWeaponNOVA( void );

	void PrimaryAttack_Impl( void );
	bool Reload_Impl( void );
	void WeaponIdle_Impl( void );

	CSWeaponID GetCSWeaponID_Impl( void ) const		{ return WEAPON_NOVA; }

	int GetShotgunReloadState_Impl( void ) { return m_reloadState; }

private:

	CWeaponNOVA( const CWeaponNOVA & );

	float m_flPumpTime;
	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_reloadState{ this };

};

class CWeaponSawedoff : public CWeaponCSBase
{
	[[no_unique_address]] ks::kind_stamp< CWeaponSawedoff > m_kindStamp{ this };
public:
	~CWeaponSawedoff();
private:
	[[= ks::reflect::NetTable{ .name = "DT_WeaponSawedoff" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CWeaponSawedoff, CWeaponCSBase );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	
	CWeaponSawedoff( void );

	void PrimaryAttack_Impl( void );
	bool Reload_Impl( void );
	void WeaponIdle_Impl( void );

	CSWeaponID GetCSWeaponID_Impl( void ) const		{ return WEAPON_SAWEDOFF; }

	int GetShotgunReloadState_Impl( void ) { return m_reloadState; }

private:

	CWeaponSawedoff( const CWeaponSawedoff & );

	float m_flPumpTime;
	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_reloadState{ this };

};

class CWeaponSG552 : public CWeaponCSBaseGun
{
	[[no_unique_address]] ks::kind_stamp< CWeaponSG552 > m_kindStamp{ this };
public:
	~CWeaponSG552();
private:
	[[= ks::reflect::NetTable{ .name = "DT_WeaponSG552" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CWeaponSG552, CWeaponCSBaseGun );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	
	CWeaponSG552();

	void PrimaryAttack_Impl();
	CSWeaponID GetCSWeaponID_Impl( void ) const		{ return WEAPON_SG552; }

private:

	CWeaponSG552( const CWeaponSG552 & );
};

class CWeaponTaser : public CWeaponCSBaseGun
{
	[[no_unique_address]] ks::kind_stamp< CWeaponTaser > m_kindStamp{ this };
public:
	~CWeaponTaser();
private:
	[[= ks::reflect::NetTable{ .name = "DT_WeaponTaser" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CWeaponTaser, CWeaponCSBaseGun );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	
	CWeaponTaser();

	 void Precache_Impl();
	void PrimaryAttack_Impl( void );
	const char* GetMuzzleFlashEffectName_1stPerson( void );
	const char* GetMuzzleFlashEffectName_3rdPerson( void );

	bool Holster_Impl( CBaseCombatWeapon *pSwitchingTo );
	void ItemPostFrame_Impl();

	CSWeaponID GetCSWeaponID_Impl( void ) const		{ return WEAPON_TASER; }

private:
	CWeaponTaser( const CWeaponTaser& );
	float	m_fFireTime;
};

class CWeaponXM1014 : public CWeaponCSBase
{
	[[no_unique_address]] ks::kind_stamp< CWeaponXM1014 > m_kindStamp{ this };
public:
	~CWeaponXM1014();
private:
	[[= ks::reflect::NetTable{ .name = "DT_WeaponXM1014" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CWeaponXM1014, CWeaponCSBase );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	
	CWeaponXM1014( void );

	void PrimaryAttack_Impl( void );
	bool Reload_Impl( void );
	void WeaponIdle_Impl( void );

	CSWeaponID GetCSWeaponID_Impl( void ) const		{ return WEAPON_XM1014; }

	int GetShotgunReloadState_Impl( void ) { return m_reloadState; }

private:

	CWeaponXM1014( const CWeaponXM1014 & );

	float m_flPumpTime;
	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_reloadState{ this };	// special reload state for shotgun

};
