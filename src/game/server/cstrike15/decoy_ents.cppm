// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2011 Valve Corporation
// Copyright (c) Valve Corporation

module;
#include "eiface.h"
#include "igameevents.h"
#include "networkvar.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "tier2/resourceprecacher.h"
#include "vphysics_interface.h"
#include "../ai_criteria.h"
#include "../baseentity.h"
#include "../reflect_sendtable.h"
#include "../util.h"
#include "reflect.h"
#include "../reflect_datamap.h"
#include "declare_class.h"
#include "edict.h"
#include "soundflags.h"
#include "../predictable_entity.h"
#include "worldsize.h"
module ks.server:cstrike15.decoy_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.random;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.types;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.registry;
import ks.core.dbg;
import ks.core.vprof;
import ks.tier1.fmtstr;
import ks.core.basetypes;
import ks.game.iplayeranimstate;
import ks.tier1.strtools;
import ks.game.ai_activity;
import ks.game.tempentity;
import ks.math.vector2d;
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

// The entity classes of decoy.cpp (their members are defined there), visible to :entity_kinds.

class CBuyZone : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CBuyZone > m_kindStamp{ this };
public:
	~CBuyZone();
private:
public:
	DECLARE_CLASS( CBuyZone, CBaseTrigger );
	DECLARE_DATADESC();

	CBuyZone();
	void Spawn_Impl();
	void BuyZoneTouch( CBaseEntity* pOther );

	[[= ks::reflect::Input{ .name = "SetTeam_TerroristOnly", .type = FIELD_VOID } ]] void InputSetTeam_TerroristOnly( inputdata_t& inputdata );
	[[= ks::reflect::Input{ .name = "SetTeam_CTOnly", .type = FIELD_VOID } ]] void InputSetTeam_CTOnly( inputdata_t& inputdata );
	[[= ks::reflect::Input{ .name = "SetTeam_AllTeams", .type = FIELD_VOID } ]] void InputSetTeam_AllTeams( inputdata_t& inputdata );
	[[= ks::reflect::Input{ .name = "SetTeam_None", .type = FIELD_VOID } ]] void InputSetTeam_None( inputdata_t& inputdata );

	// CBaseTrigger override
	void EndTouch_Impl( CBaseEntity *pOther ) ;

public:
	[[= ks::reflect::Key{ .name = "team", .input = true } ]] int m_LegacyTeamNum;
};

class CItemAmmo : public CItem
{
	[[no_unique_address]] ks::kind_stamp< CItemAmmo > m_kindStamp{ this };
public:
	~CItemAmmo();
private:
public:
	DECLARE_CLASS( CItemAmmo, CItem );

	bool MyTouch_Impl( CBasePlayer *pBasePlayer )
	{
		CCSPlayer *pPlayer = ToCSPlayer( pBasePlayer );
		if ( !pPlayer )
		{
			contract_assert( false );
			return false;
		}

		int ammoIndex = GetCSAmmoDef()->Index( GetAmmoName() );
		if ( ammoIndex < 0 )
		{
			contract_assert( false );
			return false;
		}

		pPlayer->GiveAmmo( GetCSAmmoDef()->GetBuySize( ammoIndex ), ammoIndex );

		return true;
	}

	const char * GetAmmoName( void ) const;
	const char * GetAmmoName_Impl( void ) const { return nullptr; }
};

class CItemAmmo50AE : public CItemAmmo
{
	[[no_unique_address]] ks::kind_stamp< CItemAmmo50AE > m_kindStamp{ this };
public:
	~CItemAmmo50AE();
private:
public:
	DECLARE_CLASS( CItemAmmo50AE, CItemAmmo );
	const char * GetAmmoName_Impl( void ) const { return BULLET_PLAYER_50AE; }
};

class CItemAmmo762MM : public CItemAmmo
{
	[[no_unique_address]] ks::kind_stamp< CItemAmmo762MM > m_kindStamp{ this };
public:
	~CItemAmmo762MM();
private:
public:
	DECLARE_CLASS( CItemAmmo762MM, CItemAmmo );
	const char * GetAmmoName_Impl( void ) const { return BULLET_PLAYER_762MM; }
};

class CItemAmmo556MM : public CItemAmmo
{
	[[no_unique_address]] ks::kind_stamp< CItemAmmo556MM > m_kindStamp{ this };
public:
	~CItemAmmo556MM();
private:
public:
	DECLARE_CLASS( CItemAmmo556MM, CItemAmmo );
	const char * GetAmmoName_Impl( void ) const { return BULLET_PLAYER_556MM; }
};

class CItemAmmo556MM_SMALL : public CItemAmmo
{
	[[no_unique_address]] ks::kind_stamp< CItemAmmo556MM_SMALL > m_kindStamp{ this };
public:
	~CItemAmmo556MM_SMALL();
private:
public:
	DECLARE_CLASS( CItemAmmo556MM_SMALL, CItemAmmo );
	const char * GetAmmoName_Impl( void ) const { return BULLET_PLAYER_556MM_SMALL; }
};

class CItemAmmo556MM_BOX : public CItemAmmo
{
	[[no_unique_address]] ks::kind_stamp< CItemAmmo556MM_BOX > m_kindStamp{ this };
public:
	~CItemAmmo556MM_BOX();
private:
public:
	DECLARE_CLASS( CItemAmmo556MM_BOX, CItemAmmo );
	const char * GetAmmoName_Impl( void ) const { return BULLET_PLAYER_556MM_BOX; }
};

class CItemAmmo338MAG : public CItemAmmo
{
	[[no_unique_address]] ks::kind_stamp< CItemAmmo338MAG > m_kindStamp{ this };
public:
	~CItemAmmo338MAG();
private:
public:
	DECLARE_CLASS( CItemAmmo338MAG, CItemAmmo );
	const char * GetAmmoName_Impl( void ) const { return BULLET_PLAYER_338MAG; }
};

class CItemAmmo9MM : public CItemAmmo
{
	[[no_unique_address]] ks::kind_stamp< CItemAmmo9MM > m_kindStamp{ this };
public:
	~CItemAmmo9MM();
private:
public:
	DECLARE_CLASS( CItemAmmo9MM, CItemAmmo );
	const char * GetAmmoName_Impl( void ) const { return BULLET_PLAYER_9MM; }
};

class CItemAmmoBuckshot : public CItemAmmo
{
	[[no_unique_address]] ks::kind_stamp< CItemAmmoBuckshot > m_kindStamp{ this };
public:
	~CItemAmmoBuckshot();
private:
public:
	DECLARE_CLASS( CItemAmmoBuckshot, CItemAmmo );
	const char * GetAmmoName_Impl( void ) const { return BULLET_PLAYER_BUCKSHOT; }
};

class CItemAmmo45ACP : public CItemAmmo
{
	[[no_unique_address]] ks::kind_stamp< CItemAmmo45ACP > m_kindStamp{ this };
public:
	~CItemAmmo45ACP();
private:
public:
	DECLARE_CLASS( CItemAmmo45ACP, CItemAmmo );
	const char * GetAmmoName_Impl( void ) const { return BULLET_PLAYER_45ACP; }
};

class CItemAmmo357SIG : public CItemAmmo
{
	[[no_unique_address]] ks::kind_stamp< CItemAmmo357SIG > m_kindStamp{ this };
public:
	~CItemAmmo357SIG();
private:
public:
	DECLARE_CLASS( CItemAmmo357SIG, CItemAmmo );
	const char * GetAmmoName_Impl( void ) const { return BULLET_PLAYER_357SIG; }
};

class CItemAmmo357SIG_P250 : public CItemAmmo
{
	[[no_unique_address]] ks::kind_stamp< CItemAmmo357SIG_P250 > m_kindStamp{ this };
public:
	~CItemAmmo357SIG_P250();
private:
public:
	DECLARE_CLASS( CItemAmmo357SIG_P250, CItemAmmo );
	const char * GetAmmoName_Impl( void ) const { return BULLET_PLAYER_357SIG_P250; }
};

class CItemAmmo357SIG_SMALL : public CItemAmmo
{
	[[no_unique_address]] ks::kind_stamp< CItemAmmo357SIG_SMALL > m_kindStamp{ this };
public:
	~CItemAmmo357SIG_SMALL();
private:
public:
	DECLARE_CLASS( CItemAmmo357SIG_SMALL, CItemAmmo );
	const char * GetAmmoName_Impl( void ) const { return BULLET_PLAYER_357SIG_SMALL; }
};

class CItemAmmo357SIG_MIN : public CItemAmmo
{
	[[no_unique_address]] ks::kind_stamp< CItemAmmo357SIG_MIN > m_kindStamp{ this };
public:
	~CItemAmmo357SIG_MIN();
private:
public:
	DECLARE_CLASS( CItemAmmo357SIG_MIN, CItemAmmo );
	const char * GetAmmoName_Impl( void ) const { return BULLET_PLAYER_357SIG_MIN; }
};

class CItemAmmo57MM : public CItemAmmo
{
	[[no_unique_address]] ks::kind_stamp< CItemAmmo57MM > m_kindStamp{ this };
public:
	~CItemAmmo57MM();
private:
public:
	DECLARE_CLASS( CItemAmmo57MM, CItemAmmo );
	const char * GetAmmoName_Impl( void ) const { return BULLET_PLAYER_57MM; }
};

class CItemAssaultSuit : public CItem
{
	[[no_unique_address]] ks::kind_stamp< CItemAssaultSuit > m_kindStamp{ this };
public:
	~CItemAssaultSuit();
private:
	public: void Spawn_Impl( void )
	{ 
		Precache( );
		CItem::Spawn_Impl( );
	}
	private:
	
	public: void Precache_Impl( void )
	{
		PrecacheScriptSound( "BaseCombatCharacter.ItemPickup2" );
	}
	private:public:
	
	
	bool MyTouch_Impl( CBasePlayer *pBasePlayer )
	{
		CCSPlayer *pPlayer = ToCSPlayer( pBasePlayer );
		if ( !pPlayer )
		{
			contract_assert( false );
			return false;
		}

		pPlayer->m_bHasHelmet = true;
		pPlayer->SetArmorValue( 100 );
		pPlayer->RecalculateCurrentEquipmentValue();

		if ( pPlayer->IsAlive() )
		{
			CBroadcastRecipientFilter filter;

			if (pPlayer->GetTeamNumber() == TEAM_CT)
			{
				// Play the CT Suit sound
				EmitSound(filter, entindex(), "Player.EquipArmor_CT");

			}
			else
			{
				// Play the T Suit sound
				EmitSound(filter, entindex(), "Player.EquipArmor_T");
			}

			//EmitSound( filter, entindex(), "BaseCombatCharacter.ItemPickup2" );
		}

		return true;		
	}
private:
};

class CItemHeavyAssaultSuit : public CItemAssaultSuit
{
	[[no_unique_address]] ks::kind_stamp< CItemHeavyAssaultSuit > m_kindStamp{ this };
	template < std::meta::info, const auto & > friend struct ks::closed_set;
public:
	~CItemHeavyAssaultSuit();
private:
	
// 	void Spawn( void )
// 	{
// 		Precache();
// 		CItem::Spawn();
// 	}

// 	void Precache( void )
// 	{
// 		PrecacheScriptSound( "BaseCombatCharacter.ItemPickup2" );
// 	}

	bool MyTouch_Impl( CBasePlayer *pBasePlayer )
	{
		CCSPlayer *pPlayer = ToCSPlayer( pBasePlayer );
		if ( !pPlayer )
		{
			contract_assert( false );
			return false;
		}

		pPlayer->m_bHasHelmet = true;
		pPlayer->SetArmorValue( 200 );
		pPlayer->RecalculateCurrentEquipmentValue();
		pPlayer->m_bHasHeavyArmor = true;

		if ( pPlayer->IsAlive() )
		{
			CBroadcastRecipientFilter filter;

			if (pPlayer->GetTeamNumber() == TEAM_CT)
			{
				// Play the CT Suit sound
				pPlayer->EmitSound("Player.EquipArmor_CT");

			}
			else
			{
				// Play the T Suit sound
				pPlayer->EmitSound("Player.EquipArmor_T");
			}
			//EmitSound( filter, entindex(), "BaseCombatCharacter.ItemPickup2" );
		}

		return true;
	}
private:
};

class CItemDefuser : public CItem
{
	[[no_unique_address]] ks::kind_stamp< CItemDefuser > m_kindStamp{ this };
public:
	DECLARE_CLASS( CItemDefuser, CItem );
	
	CItemDefuser();
	~CItemDefuser();

	void	Spawn_Impl( void );
	void	Precache_Impl( void );
	void	DefuserTouch( CBaseEntity *pOther );
	void	ActivateThink( void );
	
};

class CItemKevlar : public CItem
{
	[[no_unique_address]] ks::kind_stamp< CItemKevlar > m_kindStamp{ this };
public:
	~CItemKevlar();
private:
public:

	DECLARE_CLASS( CItemKevlar, CItem );

	void Spawn_Impl( void )
	{ 
		Precache( );
		BaseClass::Spawn_Impl( );
	}
	
	void Precache_Impl( void )
	{
		PrecacheScriptSound( "BaseCombatCharacter.ItemPickup2" );
	}
	
	bool MyTouch_Impl( CBasePlayer *pBasePlayer )
	{
		CCSPlayer *pPlayer = ToCSPlayer( pBasePlayer );
		if ( !pPlayer )
		{
			contract_assert( false );
			return false;
		}
		
		pPlayer->SetArmorValue( 100 );
		pPlayer->RecalculateCurrentEquipmentValue();

		if ( pPlayer->IsAlive() )
		{
			CBroadcastRecipientFilter filter;
			if (pPlayer->GetTeamNumber() == TEAM_CT)
			{
				// Play the CT Suit sound
				EmitSound(filter, entindex(), "Player.EquipArmor_CT");

			}
			else
			{
				// Play the T Suit sound
				EmitSound(filter, entindex(), "Player.EquipArmor_T");
			}

			//EmitSound( filter, entindex(), "BaseCombatCharacter.ItemPickup2" );
		}

		return true;
	}
};

class CItemNvgs : public CItem
{
	[[no_unique_address]] ks::kind_stamp< CItemNvgs > m_kindStamp{ this };
public:
	~CItemNvgs();
private:
public:

	DECLARE_CLASS( CItemNvgs, CItem );

	void Spawn_Impl( void )
	{ 
		Precache( );
		BaseClass::Spawn_Impl( );
	}
	
	void Precache_Impl( void )
	{
		PrecacheScriptSound( "BaseCombatCharacter.ItemPickup2" );
	}
	
	bool MyTouch_Impl( CBasePlayer *pBasePlayer )
	{
		CCSPlayer *pPlayer = ToCSPlayer( pBasePlayer );
		if ( !pPlayer )
		{
			contract_assert( false );
			return false;
		}

		pPlayer->m_bHasNightVision = true;

		if ( pPlayer->IsAlive() )
		{
			CBroadcastRecipientFilter filter;

			if (pPlayer->GetTeamNumber() == TEAM_CT)
			{
				// Play the CT Suit sound
				EmitSound(filter, entindex(), "Player.EquipArmor_CT");

			}
			else
			{
				// Play the T Suit sound
				EmitSound(filter, entindex(), "Player.EquipArmor_T");
			}

			//EmitSound( filter, entindex(), "BaseCombatCharacter.ItemPickup2" );
		}

		return true;
	}
};

class CTraceFilterNoPlayersAndFlashbangPassableAnims : public CTraceFilterNoPlayers
{
public:
	~CTraceFilterNoPlayersAndFlashbangPassableAnims();
private:
public:
	CTraceFilterNoPlayersAndFlashbangPassableAnims( const IHandleEntity *passentity = nullptr, int collisionGroup = COLLISION_GROUP_NONE );

	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask );
};
