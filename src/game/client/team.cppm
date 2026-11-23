// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2008 Valve Corporation
// Copyright (c) 2026-2026 oknyshuk

module;
#include <wchar.h>
#include "cdll_int.h"
#include "client_class.h"
#include "reflect_predmap.h"
#include "reflect_recvtable.h"
#include "declare_class.h"
#include "reflect_annotations.h"
#include "bspflags.h"
#include "const.h"
#include "materialsystem/imesh.h"
#include "vphysics_interface.h"
#include "worldsize.h"
#include "bspfile.h"
#include "client_textmessage.h"
#include "localize/ilocalize.h"
#include "edict.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialproxy.h"
#include "materialsystem/imaterialvar.h"
#include "imaterialproxydict.h"
#include "iclientrenderable.h"
#include "materialsystem/itexture.h"
#include "cmodel.h"
#include "collisionutils.h"
#include "engine/ICollideable.h"
#include "cdll_client_int.h"
#include "engine/ivmodelinfo.h"
#include "networksystem/inetworksystem.h"
#include "dt_recv.h"
#include "engine/IEngineTrace.h"
#include "icliententity.h"
#include "mathlib/IceKey.H"
#include "model_types.h"
#include "vphysics/object_hash.h"
#include "dt_send.h"
#include "networkvar.h"
#include "predictable_entity.h"
module ks.client:team;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.tier1.vector_ops;
import ks.game.gamemovement;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.bitbuf;
import ks.core.dbg;
import ks.game.mapentities_shared;
import ks.game.shareddefs;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.tier1.exprevaluator;
import ks.tier1.interfaces;
import ks.math.vmatrix;
import ks.tier1.keyvalues;
import ks.game.entity_cast;
import ks.math.ssemath;
import ks.core.platform;
import ks.game.in_buttons;
import ks.game.triggers_shared;
import ks.core.types;
import ks.core.numeric;
import ks.tier1.checksum_md5;
import ks.core.wchartypes;
import ks.tier1.checksum_crc;
import ks.core.cmdline;
import ks.core.random;
import ks.core.scratcharena;
import ks.math.vector2d;
import ks.math.vplane;
import ks.math.ssequaternion;
import :achievements_and_stats_interface;
import :clientmode;
import :core_types;
import :econ.econ_item_schema_minimal;
import :effects;
import :entity_core;
import :entity_list;
import :game_system;
import :precache;
import :props;
import :shared_defs;
import :triggers;

// The entity classes of team.cpp (a partition, so the closed set of entity kinds can see them).

	class CHandleTest : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CHandleTest > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CHandleTest() noexcept;
	CHandleTest( const CHandleTest & ) = delete;
	CHandleTest &operator=( const CHandleTest & ) = delete;
private:
	[[= ks::reflect::NetTable{ .name = "DT_HandleTest" } ]]
	static constexpr bool ks_class = true;

	public:
		DECLARE_CLASS( CHandleTest, CBaseEntity );
		DECLARE_CLIENTCLASS();
		
		CHandleTest()
		{
		}

		void OnDataChanged_Impl( DataUpdateType_t type )
		{
			Msg( "m_bSendHandle: %d, m_Handle.Get: 0x%p\n", m_bSendHandle, m_Handle.Get() );
		}

		[[= ks::reflect::Net{} ]] EHANDLE m_Handle;
		[[= ks::reflect::Net{} ]] bool m_bSendHandle;
	};

namespace DT_ProxyToggle_ProxiedData { extern RecvTable g_RecvTable; }

class CTest_ProxyToggle_Networkable : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CTest_ProxyToggle_Networkable > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_ProxyToggle_ProxiedData", .base = false } ]]
	[[= ks::reflect::NetTable{ .name = "DT_ProxyToggle" } ]]
	[[= ks::reflect::SubTable<"blah", &DT_ProxyToggle_ProxiedData::g_RecvTable>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTest_ProxyToggle_Networkable, CBaseEntity );
	DECLARE_CLIENTCLASS();

			CTest_ProxyToggle_Networkable();
			~CTest_ProxyToggle_Networkable() noexcept;
	[[= ks::reflect::Net{ .table = "DT_ProxyToggle_ProxiedData" } ]] int		m_WithProxy;
};

class CTestTraceline : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CTestTraceline > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_TestTraceline", .base = false } ]]
	[[= ks::reflect::From<"m_clrRender", ks::reflect::Net{}, RecvProxy_Int32ToColor32>{} ]]
	[[= ks::reflect::From<"m_vecNetworkOrigin", ks::reflect::Net{ .wire = "m_vecOrigin" }>{} ]]
	[[= ks::reflect::From<"m_angNetworkAngles", ks::reflect::Net{ .wire = "m_angRotation", .index = 0 }>{} ]]
	[[= ks::reflect::From<"m_angNetworkAngles", ks::reflect::Net{ .wire = "m_angRotation", .index = 1 }>{} ]]
	[[= ks::reflect::From<"m_angNetworkAngles", ks::reflect::Net{ .wire = "m_angRotation", .index = 2 }>{} ]]
	[[= ks::reflect::From<"m_hNetworkMoveParent", ks::reflect::Net{ .wire = "moveparent" }, RecvProxy_IntToMoveParent>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTestTraceline, CBaseEntity );
	DECLARE_CLIENTCLASS();

					CTestTraceline();
	~CTestTraceline() noexcept;

// IClientEntity overrides.
public:
	int			DrawModel_Impl( int flags, const RenderableInstance_t &instance );
	bool		ShouldDraw_Impl() { return true; }

private:
	void DrawCube( Vector& center, unsigned char* pColor );
	IMaterial* m_pWireframe;
};

class CTriggerPlayerMovement : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerPlayerMovement > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_TriggerPlayerMovement" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTriggerPlayerMovement, CBaseTrigger );
	DECLARE_CLIENTCLASS();

	CTriggerPlayerMovement();
	~CTriggerPlayerMovement() noexcept;

	void StartTouch_Impl( CBaseEntity *pOther );
	void EndTouch_Impl( CBaseEntity *pOther );

protected:

	public: void UpdatePartitionListEntry_Impl();
	protected:

public:
	CTriggerPlayerMovement	*m_pNext;
};

class CTriggerSoundOperator : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerSoundOperator > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_TriggerSoundOperator" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTriggerSoundOperator, CBaseTrigger );
	DECLARE_CLIENTCLASS();

	CTriggerSoundOperator();
	~CTriggerSoundOperator() noexcept;

	void StartTouch_Impl( CBaseEntity *pOther );
	void EndTouch_Impl( CBaseEntity *pOther );

protected:
	public: void UpdatePartitionListEntry_Impl();
	protected:

	[[= ks::reflect::Net{} ]] int m_nSoundOperator;
	void UpdateSosVar( bool bTouchingNow );

public:
	CTriggerSoundOperator	*m_pNext;
};

class [[= MaterialProxyName{ .name = "TextureScroll" } ]] CTextureScrollMaterialProxy : public IMaterialProxy
{
public:
	CTextureScrollMaterialProxy();
	~CTextureScrollMaterialProxy() noexcept;
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );
	IMaterial *GetMaterial_Impl();

public:
	IMaterialVar *m_pTextureScrollVar;
	CFloatInput m_TextureScrollRate;
	CFloatInput m_TextureScrollAngle;
	CFloatInput m_TextureScale;
};

class [[= MaterialProxyName{ .name = "CurrentTime" } ]] CTimeMaterialProxy : public CResultProxy
{
public:
	void OnBind_Impl( void *pC_BaseEntity );
};

class CViewportClientSystem : public IGameSystem
{
public:
	CViewportClientSystem();

	char const *Name_Impl() { return "CViewportClientSystem"; }
	bool IsPerFrame_Impl() { return false; }

	// Init, shutdown
	bool Init_Impl()
	{
		for ( int hh = 0; hh < MAX_SPLITSCREEN_PLAYERS; ++hh )
		{
			ACTIVE_SPLITSCREEN_PLAYER_GUARD_UI( hh );
			GetClientMode()->Layout();
		}
		return true;
	}
	void PostInit_Impl() {}
	void Shutdown_Impl() {}
	void LevelInitPreEntity_Impl() {}
	void LevelInitPostEntity_Impl() {}
	void LevelShutdownPreEntity_Impl() {}
	void LevelShutdownPostEntity_Impl() {}
	void SafeRemoveIfDesired_Impl() {}

	void OnSave_Impl() {}
	void OnRestore_Impl() {}

};

class CTraceFilterEntity : public CTraceFilterSimple
{
	DECLARE_CLASS( CTraceFilterEntity, CTraceFilterSimple );

public:
	CTraceFilterEntity( CBaseEntity *pEntity, int nCollisionGroup );

	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
		if ( !pEntity )
			return false;

		// Check parents against each other
		// NOTE: Don't let siblings/parents collide.
		if ( UTIL_EntityHasMatchingRootParent( m_pRootParent, pEntity ) )
			return false;

		if ( m_checkHash )
		{
			if ( g_EntityCollisionHash->IsObjectPairInHash( m_pEntity, pEntity ) )
				return false;
		}

		return BaseClass::ShouldHitEntity( pHandleEntity, contentsMask );
	}

private:

	CBaseEntity *m_pRootParent;
	CBaseEntity *m_pEntity;
	bool		m_checkHash;
};

class CTraceFilterEntityIgnoreOther : public CTraceFilterEntity
{
	DECLARE_CLASS( CTraceFilterEntityIgnoreOther, CTraceFilterEntity );
public:
	CTraceFilterEntityIgnoreOther( CBaseEntity *pEntity, const IHandleEntity *pIgnore, int nCollisionGroup );

	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		if ( pHandleEntity == m_pIgnoreOther )
			return false;

		return BaseClass::ShouldHitEntity( pHandleEntity, contentsMask );
	}

private:
	const IHandleEntity *m_pIgnoreOther;
};
