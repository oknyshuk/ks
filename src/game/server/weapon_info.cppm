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
module ks.server:weapon_info;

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
import :core_types;
import :econ.econ_item_schema_minimal;
import :entity;
import :entity_core;
import :game_system;
import :shared_defs;

using namespace ::ks::reflect;

// Item quality enums stub
enum
{
	AE_NORMAL = 0,
	AE_UNIQUE = 1,
};

// Operator enums stub
enum
{
	k_EOperator_String_EQ = 0,
};

// Item generation stub
class CItemSelectionCriteria
{
public:
	void SetQuality( int ) {}
	void BAddCondition( const char*, int, const char*, bool ) {}
};

class CItemGeneration
{
public:
	CBaseEntity* GenerateItemFromScriptData( void*, const Vector&, const QAngle&, const char* ) { return nullptr; }
	CBaseEntity* GenerateRandomItem( void*, const Vector&, const QAngle& ) { return nullptr; }
};

inline CItemGeneration* ItemGeneration() { static CItemGeneration s; return &s; }

// Combined item ID stub
inline uint64 CombinedItemIdMakeFromDefIndexAndPaint( uint16, int ) { return 0; }

// Unacknowledged item reasons stub
enum unacknowledged_item_inventory_positions_t
{
	UNACK_ITEM_DROPPED = 1,
	UNACK_ITEM_CRAFTED,
	UNACK_ITEM_TRADED,
	UNACK_ITEM_PURCHASED,
	UNACK_ITEM_FOUND_IN_CRATE,
	UNACK_ITEM_GIFTED,
	UNACK_ITEM_SUPPORT,
	UNACK_ITEM_PROMOTION,
	UNACK_ITEM_EARNED,
	UNACK_ITEM_REFUNDED,
};

// Sticker attribute IDs stub
enum EStickerAttributeType
{
	k_EStickerAttribute_ID = 0,
	k_EStickerAttribute_Wear,
	k_EStickerAttribute_Scale,
	k_EStickerAttribute_Rotation,
};

// Locchar type
typedef wchar_t locchar_t;

// Get unacknowledged reason stub
inline int GetUnacknowledgedReason( uint32 ) { return 0; }

// Kill eater attribute pair stubs
inline const CEconItemAttributeDefinition* GetKillEaterAttrPair_Score( int ) { return nullptr; }

inline const CEconItemAttributeDefinition* GetKillEaterAttrPair_Type( int ) { return nullptr; }

// Combined tint ID helper stub
inline uint8 CombinedTintIDGetHSVID( uint32 ) { return 0; }

// Viewmodel hand activity translation stub
inline int TranslateViewmodelHandActivity( int activity ) { return activity; }

// GEconItemSchema returns the same as GetItemSchema
inline CEconItemSchema& GEconItemSchema() { return *GetItemSchema(); }

// Stub for FindAttribute_UnsafeBitwiseCast
template<typename T, typename U, typename V>
inline bool FindAttribute_UnsafeBitwiseCast( U*, const CSchemaAttributeDefHandle&, V* ) { return false; }

template<typename T, typename U, typename V>
inline bool FindAttribute_UnsafeBitwiseCast( U*, const CEconItemAttributeDefinition*, V* ) { return false; }

int GetWeaponSoundFromString( const char *pszString );

inline constexpr auto MAX_SHOOT_SOUNDS = 16; // Maximum number of shoot sounds per shoot type

inline constexpr const char *WEAPON_PRINTNAME_MISSING = "!!! Missing printname on weapon";


struct CWeaponInfoLookupListLess
{
	bool operator()( const WeaponInfoLookup *src1, const WeaponInfoLookup *src2 ) const
	{
		return src1->m_iszAttribClassName.Get() < src2->m_iszAttribClassName.Get();
	}
};

WEAPON_FILE_INFO_HANDLE LookupWeaponInfoSlot( const char *name );

CCSWeaponInfo *GetFileWeaponInfoFromHandle( WEAPON_FILE_INFO_HANDLE handle );

WEAPON_FILE_INFO_HANDLE GetInvalidWeaponInfoHandle( void );

void PrecacheFileWeaponInfoDatabase();

// 
// Read a possibly-encrypted KeyValues file in. 
// If pICEKey is NULL, then it appends .txt to the filename and loads it as an unencrypted file.
// If pICEKey is non-NULL, then it appends .ctx to the filename and loads it as an encrypted file.
//
// (This should be moved into a more appropriate place).
//
KeyValues* ReadEncryptedKVFile( IFileSystem *filesystem, const char *szFilenameWithoutExtension, const unsigned char *pICEKey, bool bForceReadEncryptedFile = false );

// Each game implements this. It can return a derived class and override Parse() if it wants.
extern CCSWeaponInfo* CreateWeaponInfo();

extern void LoadEquipmentData();

class CWeaponDatabase : public CAutoGameSystem, public CGameEventListener
{
	template < std::meta::info, const auto & > friend struct ks::closed_set;
public:
	CWeaponDatabase();

	void Reset();
	bool LoadManifest();
	void PrecacheAllWeapons();
	void RefreshAllWeapons();

	WEAPON_FILE_INFO_HANDLE FindWeaponInfo( const char *name );
	CCSWeaponInfo *GetFileWeaponInfoFromHandle( WEAPON_FILE_INFO_HANDLE handle );

protected:
	friend void LoadEquipmentData();

	bool Init_Impl();

	WEAPON_FILE_INFO_HANDLE FindOrCreateWeaponInfo( const char *name );
	bool LoadWeaponDataFromFile( IFileSystem* filesystem, const char *szWeaponName, const unsigned char *pICEKey );

public:
	void FireGameEvent( IGameEvent *event );

private:
	// Handles are dense indices into m_WeaponInfos, held by weapons; the dict maps names to them.
	std::vector< std::unique_ptr< CCSWeaponInfo > > m_WeaponInfos;
	ks::idict< WEAPON_FILE_INFO_HANDLE > m_WeaponInfoDatabase;
	bool m_bPreCached;
};

extern CWeaponDatabase g_WeaponDatabase;

// If this is set, then the game code needs to make sure to send player animation events
// to the local player if he's the one being watched.
extern ConVar cl_showanimstate;

inline constexpr auto INVALID_ITEM_DEF_INDEX = ((item_definition_index_t)0);

inline constexpr auto MAX_EQUIPMENT = (EQUIPMENT_MAX - EQUIPMENT_FIRST);

enum
{
	ITEM_PRICE_KEVLAR = 650,
	ITEM_PRICE_HELMET = 350,
	ITEM_PRICE_ASSAULTSUIT = ITEM_PRICE_KEVLAR + ITEM_PRICE_HELMET,
	ITEM_PRICE_HEAVYASSAULTSUIT = 1250,
	ITEM_PRICE_DEFUSEKIT = 400,
	ITEM_PRICE_NVG = 1250,
};


void PrepareEquipmentInfo( void );

class WeaponRecoilData
{
public:

	WeaponRecoilData();
	~WeaponRecoilData();

	void GetRecoilOffsets( CWeaponCSBase *pWeapon, int iMode, int iIndex, float& fAngle, float &fMagnitude );
	void GenerateRecoilPatternForItemDefinition( item_definition_index_t idx );

private:

	struct RecoilOffset
	{
		float	fAngle;
		float	fMagnitude;
	};

	struct RecoilData
	{
		// A constructor of its own: GCC 17 takes the imported array member for incomplete when
		// std::make_unique value-initializes the struct.
		RecoilData() : iItemDefIndex( 0 ), recoilTable{} {}

		item_definition_index_t		iItemDefIndex;
		RecoilOffset				recoilTable[2][64];
	};

	std::map< item_definition_index_t, std::unique_ptr< RecoilData > > m_mapRecoilTables;

	void GenerateRecoilTable( RecoilData *data );

};

//--------------------------------------------------------------------------------------------------------
// Utility conversion functions 
//--------------------------------------------------------------------------------------------------------
const char* WeaponClassAsString( CSWeaponType weaponType );

CSWeaponType WeaponClassFromString( const char * weaponType );

CSWeaponType WeaponClassFromWeaponID( CSWeaponID weaponID );

const char* WeaponIdAsString( CSWeaponID weaponID );

CSWeaponID WeaponIdFromString( const char *szWeaponName );

const char *WeaponIDToAlias( int id );

CSWeaponID AliasToWeaponID( const char *szAlias );

const CCSWeaponInfo* GetWeaponInfo( CSWeaponID weaponID );

bool IsGunWeapon( CSWeaponType weaponType );
