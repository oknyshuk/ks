// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "irecipientfilter.h"
#include "networkvar.h"
#include "shattersurfacetypes.h"
#include "reflect_annotations.h"
#include "server_class.h"
#include "reflect_sendtable.h"
#include "eiface.h"
#include "worldsize.h"
#include "declare_class.h"
#include "edict.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "baseentity.h"
#include "util.h"
module ks.server:te_ents;

import ks.core.basetypes;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.exprevaluator;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.math.mathlib;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.game.tempentity;
import ks.core.wchartypes;
import ks.game.cstrike15.playerdecals_signature;
import ks.tier1.vector_ops;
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

// The entity classes of te.cpp (their members are defined there), visible to :entity_kinds.

inline constexpr auto MAX_SPLINE_POINTS = 16;
enum
{
	BUBBLE_TRAIL_COUNT_BITS = 8,
	BUBBLE_TRAIL_MAX_COUNT = ( (1 << BUBBLE_TRAIL_COUNT_BITS) - 1 ),
};

class CFEPlayerDecal : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFEPlayerDecal > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_FEPlayerDecal" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFEPlayerDecal, CBaseEntity );

	CFEPlayerDecal() {
		static int s_nUniqueID = 0;
		m_nUniqueID = ++ s_nUniqueID;
		if ( s_nUniqueID >= ( (1<<16) - 1 ) )
			s_nUniqueID = 1;

		m_unAccountID = 0;
		m_unTraceID = 0;
		m_rtGcTime = 0;

		SetEffects( EF_NOINTERP );
		SetPredictionEligible( false );
		
		m_vecEndPos.Init();
		m_vecStart.Init();
		m_vecRight.Init();
		m_vecNormal.Init();
		m_nPlayer = 0;
		m_nEntity = 0;
		m_nHitbox = 0;
		m_nTintID = 0;

		m_flCreationTime = gpGlobals->curtime;

		m_nVersion = 0;
		for ( int k = 0; k < PLAYERDECALS_SIGNATURE_BYTELEN; ++ k ) m_ubSignature.Set( k, 0 );

		SetThink( &CBaseEntity::SUB_Remove );
		SetNextThink( gpGlobals->curtime + PLAYERDECALS_DURATION_SOLID + PLAYERDECALS_DURATION_FADE2 );

		// Add us to the list
		s_arrFEPlayerDecals.push_back( this );

		// If we have too many then force expire older ones
		while ( std::ssize( s_arrFEPlayerDecals ) >
			PLAYERDECALS_LIMIT_COUNT
			)
		{
			CFEPlayerDecal *pOther = s_arrFEPlayerDecals.front();
			s_arrFEPlayerDecals.erase( s_arrFEPlayerDecals.begin(), s_arrFEPlayerDecals.begin() + 1 );
			pOther->SetNextThink( gpGlobals->curtime );	// must be SUB_Remove
		}
	}
	~CFEPlayerDecal( void )
	{
		// Remove us from the list
		// Normally we would be first in the list anyways,
		// and even if we are not it's a small number of entries to scan
		( void ) ks::erase_first( s_arrFEPlayerDecals, this );
	}

	// Make sure clients get all the spray entities in the same order
	int UpdateTransmitState_Impl() { return SetTransmitState( FL_EDICT_ALWAYS ); }

	DECLARE_SERVERCLASS();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nUniqueID{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_UNSIGNED } ]] ks::net::var< uint32 > m_unAccountID{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_UNSIGNED } ]] ks::net::var< uint32 > m_unTraceID{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_UNSIGNED } ]] ks::net::var< uint32 > m_rtGcTime{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecEndPos{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecStart{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecRight{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecNormal{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nPlayer{ this };
	[[= ks::reflect::Net{ .bits = MAX_EDICT_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nEntity{ this };
	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nHitbox{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flCreationTime{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nTintID{ this };
	[[= ks::reflect::Net{ .bits = 3, .flags = SPROP_UNSIGNED } ]] ks::net::var< uint8 > m_nVersion{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::array< uint8, PLAYERDECALS_SIGNATURE_BYTELEN > m_ubSignature{ this };

private:
	static std::vector< CFEPlayerDecal * > s_arrFEPlayerDecals;
};

class CTEMetalSparks : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEMetalSparks", .base = false } ]]
	static constexpr bool ks_class = true;

DECLARE_CLASS( CTEMetalSparks, CBaseTempEntity );

public:
					CTEMetalSparks( const char *name );
	~CTEMetalSparks( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );

	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecPos{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecDir{ this };
};

class CTEArmorRicochet : public CTEMetalSparks
{
	[[= ks::reflect::NetTable{ .name = "DT_TEArmorRicochet" } ]]
	static constexpr bool ks_class = true;

DECLARE_CLASS( CTEArmorRicochet, CTEMetalSparks );

public:
	CTEArmorRicochet( const char *name );
	DECLARE_SERVERCLASS_NONVIRTUAL();
};

class CTEBeamEntPoint : public CTEBaseBeam
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBeamEntPoint" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBeamEntPoint, CTEBaseBeam );
	DECLARE_SERVERCLASS_NONVIRTUAL();

					CTEBeamEntPoint( const char *name );
	~CTEBeamEntPoint( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
public:
	[[= ks::reflect::Net{ .bits = 24, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nStartEntity{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecStartPoint{ this };
	[[= ks::reflect::Net{ .bits = 24, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nEndEntity{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecEndPoint{ this };
};

class CTEBeamEnts : public CTEBaseBeam
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBeamEnts" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBeamEnts, CTEBaseBeam );
	DECLARE_SERVERCLASS_NONVIRTUAL();

					CTEBeamEnts( const char *name );
	~CTEBeamEnts( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );

public:
	[[= ks::reflect::Net{ .bits = 24, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nStartEntity{ this };
	[[= ks::reflect::Net{ .bits = 24, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nEndEntity{ this };
};

class CTEBeamFollow : public CTEBaseBeam
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBeamFollow" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CTEBeamFollow, CTEBaseBeam );
public:

	DECLARE_SERVERCLASS_NONVIRTUAL();

					CTEBeamFollow( const char *name );
	~CTEBeamFollow( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );

public:

	[[= ks::reflect::Net{ .bits = 24, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iEntIndex{ this };
};

class CTEBeamLaser : public CTEBaseBeam
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBeamLaser" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CTEBeamLaser, CTEBaseBeam );
public:
	DECLARE_SERVERCLASS_NONVIRTUAL();

					CTEBeamLaser( const char *name );
	~CTEBeamLaser( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
public:
	[[= ks::reflect::Net{ .bits = 24, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nStartEntity{ this };
	[[= ks::reflect::Net{ .bits = 24, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nEndEntity{ this };
};

class CTEBeamPoints : public CTEBaseBeam
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBeamPoints" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBeamPoints, CTEBaseBeam );
	DECLARE_SERVERCLASS_NONVIRTUAL();

					CTEBeamPoints( const char *name );
	~CTEBeamPoints( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecStartPoint{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecEndPoint{ this };
};

class CTEBeamRing : public CTEBaseBeam
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBeamRing" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBeamRing, CTEBaseBeam );
	DECLARE_SERVERCLASS_NONVIRTUAL();

					CTEBeamRing( const char *name );
	~CTEBeamRing( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
public:
	[[= ks::reflect::Net{ .bits = MAX_EDICT_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nStartEntity{ this };
	[[= ks::reflect::Net{ .bits = MAX_EDICT_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nEndEntity{ this };
};

class CTEBeamRingPoint : public CTEBaseBeam
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBeamRingPoint" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBeamRingPoint, CTEBaseBeam );
	DECLARE_SERVERCLASS_NONVIRTUAL();

					CTEBeamRingPoint( const char *name );
	~CTEBeamRingPoint( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecCenter{ this };
	[[= ks::reflect::Net{ .bits = 16, .low = 0.0f, .high = 4096.0f, .flags = SPROP_ROUNDUP } ]] ks::net::var< float > m_flStartRadius{ this };
	[[= ks::reflect::Net{ .bits = 16, .low = 0.0f, .high = 4096.0f, .flags = SPROP_ROUNDUP } ]] ks::net::var< float > m_flEndRadius{ this };
};

class CTEBeamSpline : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBeamSpline", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBeamSpline, CBaseTempEntity );

					CTEBeamSpline( const char *name );
	~CTEBeamSpline( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .varlen = true } ]] ks::net::array< Vector, MAX_SPLINE_POINTS > m_vecPoints{ this };
	[[= ks::reflect::Net{ .bits = 5, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nPoints{ this };
};

class CTEBloodSprite : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBloodSprite", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBloodSprite, CBaseTempEntity );

					CTEBloodSprite( const char *name );
	~CTEBloodSprite( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );

	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecDirection{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nSprayModel{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nDropModel{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > r{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > g{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > b{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > a{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nSize{ this };
};

class CTEBloodStream : public CTEParticleSystem
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBloodStream" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBloodStream, CTEParticleSystem );

					CTEBloodStream( const char *name );
	~CTEBloodStream( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = 11, .low = -10.0, .high = 10.0, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecDirection{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > r{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > g{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > b{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > a{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nAmount{ this };
};

class CTEBreakModel : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBreakModel" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBreakModel, CBaseTempEntity );

					CTEBreakModel( const char *name );
	~CTEBreakModel( void );

	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecSize{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecVelocity{ this };
	[[= ks::reflect::Net{ .bits = 13, .index = 2 } ]]  [[= ks::reflect::Net{ .bits = 13, .index = 1 } ]]  [[= ks::reflect::Net{ .bits = 13, .index = 0 } ]] ks::net::vec< QAngle > m_angRotation{ this };
	[[= ks::reflect::Net{ .bits = 9, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nRandomization{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nModelIndex{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nCount{ this };
	[[= ks::reflect::Net{ .bits = 10, .low = 0, .high = 102.4 } ]] ks::net::var< float > m_fTime{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nFlags{ this };
};

class CTEBSPDecal : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBSPDecal" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBSPDecal, CBaseTempEntity );

					CTEBSPDecal( const char *name );
	~CTEBSPDecal( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .bits = MAX_EDICT_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nEntity{ this };
	[[= ks::reflect::Net{ .bits = 9, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nIndex{ this };
};

class CTEBubbles : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBubbles" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBubbles, CBaseTempEntity );

					CTEBubbles( const char *name );
	~CTEBubbles( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecMins{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecMaxs{ this };
	[[= ks::reflect::Net{ .bits = 17, .low = MIN_COORD_INTEGER, .high = MAX_COORD_INTEGER } ]] ks::net::var< float > m_fHeight{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nModelIndex{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nCount{ this };
	[[= ks::reflect::Net{ .bits = 17, .low = MIN_COORD_INTEGER, .high = MAX_COORD_INTEGER } ]] ks::net::var< float > m_fSpeed{ this };
};

class CTEBubbleTrail : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBubbleTrail" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBubbleTrail, CBaseTempEntity );

					CTEBubbleTrail( const char *name );
	~CTEBubbleTrail( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecMins{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecMaxs{ this };
	[[= ks::reflect::Net{ .bits = 17, .low = MIN_COORD_INTEGER, .high = MAX_COORD_INTEGER } ]] ks::net::var< float > m_flWaterZ{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nModelIndex{ this };
	[[= ks::reflect::Net{ .bits = BUBBLE_TRAIL_COUNT_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nCount{ this };
	[[= ks::reflect::Net{ .bits = 17, .low = MIN_COORD_INTEGER, .high = MAX_COORD_INTEGER } ]] ks::net::var< float > m_fSpeed{ this };
};

class CTEClientProjectile : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEClientProjectile" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEClientProjectile, CBaseTempEntity );

					CTEClientProjectile( const char *name );
	~CTEClientProjectile( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecVelocity{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nModelIndex{ this };
	[[= ks::reflect::Net{ .bits = 6, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nLifeTime{ this };
	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_hOwner{ this };
};

class CTEDecal : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEDecal" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEDecal, CBaseTempEntity );

					CTEDecal( const char *name );
	~CTEDecal( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecStart{ this };
	[[= ks::reflect::Net{ .bits = MAX_EDICT_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nEntity{ this };
	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nHitbox{ this };
	[[= ks::reflect::Net{ .bits = 9, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nIndex{ this };
};

class CTEDynamicLight : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEDynamicLight" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEDynamicLight, CBaseTempEntity );

					CTEDynamicLight( const char *name );
	~CTEDynamicLight( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );

	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = 0, .high = 2560.0, .flags = SPROP_ROUNDUP } ]] ks::net::var< float > m_fRadius{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > r{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > g{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > b{ this };
	[[= ks::reflect::Net{ .bits = 8 } ]] ks::net::var< int > exponent{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = 0, .high = 25.6, .flags = SPROP_ROUNDDOWN } ]] ks::net::var< float > m_fTime{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = 0, .high = 2560.0, .flags = SPROP_ROUNDDOWN } ]] ks::net::var< float > m_fDecay{ this };
};

class CTEEffectDispatch : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEEffectDispatch" } ]]
	[[= ks::reflect::FromTable<"m_EffectData", &REFERENCE_SEND_TABLE( DT_EffectData )>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEEffectDispatch, CBaseTempEntity );

					CTEEffectDispatch( const char *name );
	~CTEEffectDispatch( void );

	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	CEffectData m_EffectData;
};

class CTEEnergySplash : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEEnergySplash", .base = false } ]]
	static constexpr bool ks_class = true;

DECLARE_CLASS( CTEEnergySplash, CBaseTempEntity );

public:
					CTEEnergySplash( const char *name );
	~CTEEnergySplash( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecPos{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecDir{ this };
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bExplosive{ this };
};

class CTEExplosion : public CTEParticleSystem
{
	[[= ks::reflect::NetTable{ .name = "DT_TEExplosion" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEExplosion, CTEParticleSystem );
	DECLARE_SERVERCLASS_NONVIRTUAL();

					CTEExplosion( const char *name );
	~CTEExplosion( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
public:
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nModelIndex{ this };
	[[= ks::reflect::Net{ .bits = 9, .low = 0.0, .high = 51.2 } ]] ks::net::var< float > m_fScale{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nFrameRate{ this };
	[[= ks::reflect::Net{ .bits = 10, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nFlags{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecNormal{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< unsigned char > m_chMaterialType{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nRadius{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nMagnitude{ this };
};

class CTEFizz : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEFizz" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEFizz, CBaseTempEntity );

					CTEFizz( const char *name );
	~CTEFizz( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );

	void	Precache( void );

	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = MAX_EDICT_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nEntity{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nModelIndex{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nDensity{ this };
	[[= ks::reflect::Net{ .bits = 16 } ]] ks::net::var< int > m_nCurrent{ this };
};

class CTEFootprintDecal : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEFootprintDecal" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEFootprintDecal, CBaseTempEntity );

					CTEFootprintDecal( const char *name );
	~CTEFootprintDecal( void );

	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecDirection{ this };											
	[[= ks::reflect::Net{ .bits = 11, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nEntity{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nIndex{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< unsigned char > m_chMaterialType{ this };
};

class CTEShatterSurface : public CBaseTempEntity
{
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CTEShatterSurface();
private:
	[[= ks::reflect::NetTable{ .name = "DT_TEShatterSurface" } ]]
	[[= ks::reflect::From<"m_uchFrontColor[0]", ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED, .wire = "m_uchFrontColor[0]" }>{} ]]
	[[= ks::reflect::From<"m_uchFrontColor[1]", ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED, .wire = "m_uchFrontColor[1]" }>{} ]]
	[[= ks::reflect::From<"m_uchFrontColor[2]", ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED, .wire = "m_uchFrontColor[2]" }>{} ]]
	[[= ks::reflect::From<"m_uchBackColor[0]", ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED, .wire = "m_uchBackColor[0]" }>{} ]]
	[[= ks::reflect::From<"m_uchBackColor[1]", ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED, .wire = "m_uchBackColor[1]" }>{} ]]
	[[= ks::reflect::From<"m_uchBackColor[2]", ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED, .wire = "m_uchBackColor[2]" }>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEShatterSurface, CBaseTempEntity );

	CTEShatterSurface( const char *name );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< QAngle > m_vecAngles{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD } ]] ks::net::vec< Vector > m_vecForce{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD } ]] ks::net::vec< Vector > m_vecForcePos{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flWidth{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flHeight{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flShardSize{ this };
	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nSurfaceType{ this };
	ks::net::array< byte, 3 > m_uchFrontColor{ this };
	ks::net::array< byte, 3 > m_uchBackColor{ this };
};

class CTEGlowSprite : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEGlowSprite" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEGlowSprite, CBaseTempEntity );

					CTEGlowSprite( const char *name );
	~CTEGlowSprite( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nModelIndex{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = 0.0, .high = 25.6, .flags = SPROP_ROUNDDOWN } ]] ks::net::var< float > m_fScale{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = 0.0, .high = 25.6, .flags = SPROP_ROUNDDOWN } ]] ks::net::var< float > m_fLife{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nBrightness{ this };
};

class CTEImpact : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEImpact" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEImpact, CBaseTempEntity );

	DECLARE_SERVERCLASS_NONVIRTUAL();

	CTEImpact( const char *name );
	~CTEImpact();

	void Precache( void );

public:

	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecNormal{ this };	//NOTENOTE: In a multi-play setup we'll probably want non-oriented effects for bandwidth
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iType{ this };
};

class CTEKillPlayerAttachments : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEKillPlayerAttachments" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEKillPlayerAttachments, CBaseTempEntity );

					CTEKillPlayerAttachments( const char *name );
	~CTEKillPlayerAttachments( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = 5, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nPlayer{ this };
};

class CTELargeFunnel : public CTEParticleSystem
{
	[[= ks::reflect::NetTable{ .name = "DT_TELargeFunnel" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTELargeFunnel, CTEParticleSystem );
	DECLARE_SERVERCLASS_NONVIRTUAL();

					CTELargeFunnel( const char *name );
	~CTELargeFunnel( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
public:
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nModelIndex{ this };
	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nReversed{ this };
};

class CTEMuzzleFlash : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEMuzzleFlash" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEMuzzleFlash, CBaseTempEntity );

	DECLARE_SERVERCLASS_NONVIRTUAL();

	CTEMuzzleFlash( const char *name );
	~CTEMuzzleFlash( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );

public:

	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< QAngle > m_vecAngles{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flScale{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nType{ this };
};

class CTEPhysicsProp : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEPhysicsProp" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEPhysicsProp, CBaseTempEntity );

					CTEPhysicsProp( const char *name );
	~CTEPhysicsProp( void );

	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .bits = 13, .enc = ks::reflect::WireEnc::Angle, .index = 0 } ]]
	    [[= ks::reflect::Net{ .bits = 13, .enc = ks::reflect::WireEnc::Angle, .index = 1 } ]]
	    [[= ks::reflect::Net{ .bits = 13, .enc = ks::reflect::WireEnc::Angle, .index = 2 } ]] ks::net::vec< QAngle > m_angRotation{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecVelocity{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nModelIndex{ this };
	[[= ks::reflect::Net{ .bits = ANIMATION_SKIN_BITS } ]] ks::net::var< int > m_nSkin{ this };
	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nFlags{ this };
	[[= ks::reflect::Net{ .bits = EF_MAX_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nEffects{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<SendProxy_Color32ToInt32, ks::reflect::WireSide::Send>{} ]] ks::net::color<> m_clrRender{ this };
};

class CTEPlayerDecal : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEPlayerDecal" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEPlayerDecal, CBaseTempEntity );

					CTEPlayerDecal( const char *name );
	~CTEPlayerDecal( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nPlayer{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecStart{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecRight{ this };
	[[= ks::reflect::Net{ .bits = MAX_EDICT_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nEntity{ this };
	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nHitbox{ this };
};

class CTEProjectedDecal : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEProjectedDecal" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEProjectedDecal, CBaseTempEntity );

					CTEProjectedDecal( const char *name );
	~CTEProjectedDecal( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .bits = 9, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nIndex{ this };
	[[= ks::reflect::Net{ .bits = 10, .low = 0, .high = 1024, .flags = SPROP_ROUNDUP } ]] ks::net::var< float > m_flDistance{ this };
	[[= ks::reflect::Net{ .bits = 10, .enc = ks::reflect::WireEnc::QAngles } ]] ks::net::vec< QAngle > m_angRotation{ this };
};

class CTEShowLine : public CTEParticleSystem
{
	[[= ks::reflect::NetTable{ .name = "DT_TEShowLine" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEShowLine, CTEParticleSystem );
	DECLARE_SERVERCLASS_NONVIRTUAL();

					CTEShowLine( const char *name );
	~CTEShowLine( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecEnd{ this };
};

class CTESmoke : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TESmoke" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTESmoke, CBaseTempEntity );

					CTESmoke( const char *name );
	~CTESmoke( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nModelIndex{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = 0.0, .high = 25.6, .flags = SPROP_ROUNDDOWN } ]] ks::net::var< float > m_fScale{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nFrameRate{ this };
};

class CTESparks : public CTEParticleSystem
{
	[[= ks::reflect::NetTable{ .name = "DT_TESparks" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTESparks, CTEParticleSystem );
	DECLARE_SERVERCLASS_NONVIRTUAL();

					CTESparks( const char *name );
	~CTESparks( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nMagnitude{ this };
	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nTrailLength{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecDir{ this };
};

class CTESprite : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TESprite" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTESprite, CBaseTempEntity );

					CTESprite( const char *name );
	~CTESprite( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );

	void	Precache( void );

	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nModelIndex{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = 0.0, .high = 25.6, .flags = SPROP_ROUNDDOWN } ]] ks::net::var< float > m_fScale{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nBrightness{ this };
};

class CTESpriteSpray : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TESpriteSpray" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTESpriteSpray, CBaseTempEntity );

					CTESpriteSpray( const char *name );
	~CTESpriteSpray( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecDirection{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_nModelIndex{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nSpeed{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = 0.0, .high = 2.56, .flags = SPROP_ROUNDDOWN } ]] ks::net::var< float > m_fNoise{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nCount{ this };
};

class CTEWorldDecal : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEWorldDecal" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEWorldDecal, CBaseTempEntity );

					CTEWorldDecal( const char *name );
	~CTEWorldDecal( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles );
	
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .bits = 9, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nIndex{ this };
};
