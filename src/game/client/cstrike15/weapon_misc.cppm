// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

module;
#include "client_class.h"
#include "edict.h"
#include "../predictable_entity.h"
#include "../reflect_predmap.h"
#include "../reflect_recvtable.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "tier2/resourceprecacher.h"
#include "vphysics_interface.h"
#include "engine/ivmodelinfo.h"
#include "inputsystem/iinputsystem.h"
#include "irecipientfilter.h"
#include "platforminputdevice.h"
#include "../cdll_client_int.h"
#include "../cdll_util.h"
#include "../shareddefs.h"
#include "declare_class.h"
#include "materialsystem/imaterialvar.h"
#include "shaderapi/ishaderapi.h"
#include "view_shared.h"
#include "../baseentity_shared.h"
module ks.client:cstrike15.weapon_misc;

import ks.core.platform;
import ks.game.in_buttons;
import ks.game.rumble_shared;
import ks.math.mathlib;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.game.ai_activity;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.game.shareddefs;
import ks.game.iplayeranimstate;
import ks.tier1.convar;
import ks.core.basetypes;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.tier1.strtools;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.dbg;
import ks.core.types;
import ks.math.vector2d;
import ks.tier1.bit_ops;
import ks.tier1.exprevaluator;
import ks.tier1.fmtstr;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.registry;
import ks.tier1.vector_ops;
import ks.core.random;
import ks.math.vmatrix;
import :achievements_and_stats_interface;
import :cstrike15.cs_player_shared;
import :cstrike15.player;
import :econ.econ_item_schema_minimal;
import :entity_core;
import :precache;
import :weapon_info;

// The entity classes of weapon_misc.cpp (a partition, so the closed set of entity kinds can see them).

class CDEagle : public CWeaponCSBaseGun
{
	[[no_unique_address]] ks::kind_stamp< CDEagle > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CDEagle() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_WeaponDEagle" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CDEagle, CWeaponCSBaseGun );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

	CDEagle();

	// overload for dryfire animation
	bool SendWeaponAnim_Impl( int iActivity );

	CSWeaponID GetCSWeaponID_Impl( void ) const		{ return WEAPON_DEAGLE; }

private:
	CDEagle( const CDEagle & );
};

class CWeaponElite : public CWeaponCSBaseGun
{
	[[no_unique_address]] ks::kind_stamp< CWeaponElite > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CWeaponElite() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_WeaponElite" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CWeaponElite, CWeaponCSBaseGun );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	
	CWeaponElite();

	void Spawn_Impl();
	void Precache_Impl();

	void PrimaryAttack_Impl();

	// We overload this so we can translate left/right fire activities
	bool SendWeaponAnim_Impl( int iActivity );

	void WeaponIdle_Impl();

	CSWeaponID GetCSWeaponID_Impl( void ) const		{ return WEAPON_ELITE; }
	bool Deploy_Impl( void );

	int		GetMuzzleAttachmentIndex_1stPerson_Impl( CBaseViewModel *pViewModel );
	int		GetMuzzleAttachmentIndex_3rdPerson_Impl( void );
	int		GetEjectBrassAttachmentIndex_3rdPerson_Impl( void );
	
protected:
	bool FiringLeft() const;

private:
	
	CWeaponElite( const CWeaponElite & );

	bool m_inPrecache;
};

class CWeaponM3 : public CWeaponCSBase
{
	[[no_unique_address]] ks::kind_stamp< CWeaponM3 > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CWeaponM3() noexcept;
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
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CWeaponNOVA() noexcept;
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
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CWeaponSawedoff() noexcept;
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
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CWeaponSG552() noexcept;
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

	bool	DoesHideViewModelWhenZoomed_Impl( void ) { return false; }

private:

	CWeaponSG552( const CWeaponSG552 & );
};

class CWeaponTaser : public CWeaponCSBaseGun
{
	[[no_unique_address]] ks::kind_stamp< CWeaponTaser > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CWeaponTaser() noexcept;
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
	const char* GetMuzzleFlashEffectName_1stPerson_Impl( void );
	const char* GetMuzzleFlashEffectName_3rdPerson_Impl( void );

	CSWeaponID GetCSWeaponID_Impl( void ) const		{ return WEAPON_TASER; }

private:
	CWeaponTaser( const CWeaponTaser& );
	float	m_fFireTime;
};

class CWeaponXM1014 : public CWeaponCSBase
{
	[[no_unique_address]] ks::kind_stamp< CWeaponXM1014 > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CWeaponXM1014() noexcept;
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
