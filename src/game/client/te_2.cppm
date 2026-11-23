// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "dlight.h"
#include "edict.h"
#include "engine/IEngineSound.h"
#include "engine/IEngineTrace.h"
#include "icliententity.h"
#include "model_types.h"
#include "tier2/resourceprecacher.h"
#include "vphysics_interface.h"
#include "cdll_client_int.h"
#include "client_class.h"
#include "declare_class.h"
#include "irecipientfilter.h"
#include "reflect_annotations.h"
#include "reflect_recvtable.h"
#include "engine/ivmodelinfo.h"
#include "engine/decal_flags.h"
#include "materialsystem/imaterialproxy.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/itexture.h"
#include "usermessages_schema.h"
#include "imaterialproxydict.h"
#include "const.h"
module ks.client:te_2;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.cmdline;
import ks.core.dbg;
import ks.core.random;
import ks.core.types;
import ks.core.vprof;
import ks.game.tempentity;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.math.vector2d;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.exprevaluator;
import ks.tier1.fixed_pool;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.intrusive_ptr;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.game.entity_cast;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.color;
import ks.core.wchartypes;
import ks.tier1.keyvalues;
import ks.game.cstrike15.playerdecals_signature;
import ks.tier1.fmtstr;
import ks.tier1.interfaces;
import ks.tier1.strtools;
import ks.vstdlib.callqueue;
import ks.vstdlib.jobthread;
import :achievements_and_stats_interface;
import :cstrike15.cs_player_shared;
import :econ.econ_item_schema_minimal;
import :effects;
import :entity_core;
import :precache;

// The entity classes of te_2.cpp (a partition, so the closed set of entity kinds can see them).

class CFEPlayerDecal : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFEPlayerDecal > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_FEPlayerDecal" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFEPlayerDecal, CBaseEntity );
	DECLARE_CLIENTCLASS();

	CFEPlayerDecal( void ) {
		m_nUniqueID = 0;
		m_unAccountID = 0;
		m_unTraceID = 0;
		m_rtGcTime = 0;
		m_vecEndPos.Init();
		m_vecStart.Init();
		m_vecRight.Init();
		m_vecNormal.Init();
		m_nPlayer = 0;
		m_nEntity = 0;
		m_nHitbox = 0;
		m_nTintID = 0;
		m_flCreationTime = 0;
		m_nVersion = 0;
		V_memset( m_ubSignature, 0, sizeof( m_ubSignature ) );

		m_bDecalReadyToApplyToWorld = false;
	}
	~CFEPlayerDecal() noexcept;
	void	PostDataUpdate_Impl( DataUpdateType_t updateType );
	void SetDestroyedOnRecreateEntities_Impl( void ) ;
	
	bool BMakeDecalReadyToApplyToWorld();
	void ApplyDecalDataToWorld();
	void MakeDecalReady( int nKey );

public:
	[[= ks::reflect::Net{} ]] int m_nUniqueID;
	[[= ks::reflect::Net{} ]] uint32 m_unAccountID;
	[[= ks::reflect::Net{} ]] uint32 m_unTraceID;
	[[= ks::reflect::Net{} ]] uint32 m_rtGcTime;
	[[= ks::reflect::Net{} ]] Vector m_vecEndPos;
	[[= ks::reflect::Net{} ]] Vector m_vecStart;
	[[= ks::reflect::Net{} ]] Vector m_vecRight;
	[[= ks::reflect::Net{} ]] Vector m_vecNormal;
	[[= ks::reflect::Net{} ]] int m_nPlayer;
	[[= ks::reflect::Net{} ]] int m_nEntity;
	[[= ks::reflect::Net{} ]] int m_nHitbox;
	[[= ks::reflect::Net{} ]] int m_nTintID;
	[[= ks::reflect::Net{} ]] float m_flCreationTime;
	[[= ks::reflect::Net{} ]] uint8 m_nVersion;
	[[= ks::reflect::Net{} ]] uint8 m_ubSignature[ PLAYERDECALS_SIGNATURE_BYTELEN ];

private:
	bool m_bDecalReadyToApplyToWorld;
};

class CTEMuzzleFlash : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEMuzzleFlash" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEMuzzleFlash, CBaseTempEntity );
	
	DECLARE_CLIENTCLASS();

					CTEMuzzleFlash( void );
	~CTEMuzzleFlash() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] Vector		m_vecOrigin;
	[[= ks::reflect::Net{} ]] QAngle		m_vecAngles;
	[[= ks::reflect::Net{} ]] float		m_flScale;
	[[= ks::reflect::Net{} ]] int			m_nType;
};

class CTEPhysicsProp : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEPhysicsProp" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEPhysicsProp, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTEPhysicsProp( void );
	~CTEPhysicsProp() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecOrigin;
	[[= ks::reflect::Net{ .index = 2 } ]] [[= ks::reflect::Net{ .index = 1 } ]] [[= ks::reflect::Net{ .index = 0 } ]] QAngle			m_angRotation;
	[[= ks::reflect::Net{} ]] Vector			m_vecVelocity;
	[[= ks::reflect::Net{} ]] int				m_nModelIndex;
	[[= ks::reflect::Net{} ]] int				m_nSkin;
	[[= ks::reflect::Net{} ]] int				m_nFlags;
	[[= ks::reflect::Net{} ]] int				m_nEffects;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_Int32ToColor32>{} ]] color32			m_clrRender;
};

class CTEPlayerDecal : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEPlayerDecal" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEPlayerDecal, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTEPlayerDecal( void );
	~CTEPlayerDecal() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

	void	Precache_Impl( void );

public:
	[[= ks::reflect::Net{} ]] int				m_nPlayer;
	[[= ks::reflect::Net{} ]] Vector			m_vecOrigin;
	[[= ks::reflect::Net{} ]] Vector			m_vecStart;
	[[= ks::reflect::Net{} ]] Vector			m_vecRight;
	[[= ks::reflect::Net{} ]] int				m_nEntity;
	[[= ks::reflect::Net{} ]] int				m_nHitbox;
};

class CTEProjectedDecal : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEProjectedDecal" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEProjectedDecal, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTEProjectedDecal( void );
	~CTEProjectedDecal() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

	void	Precache_Impl( void );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecOrigin;
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::QAngles } ]] QAngle			m_angRotation;
	[[= ks::reflect::Net{} ]] float			m_flDistance;
	[[= ks::reflect::Net{} ]] int				m_nIndex;
};

class CTEShowLine : public CTEParticleSystem
{
	[[= ks::reflect::NetTable{ .name = "DT_TEShowLine" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEShowLine, CTEParticleSystem );
	DECLARE_CLIENTCLASS();

					CTEShowLine( void );
	~CTEShowLine() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecEnd;
};

class CTESmoke : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TESmoke" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTESmoke, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTESmoke( void );
	~CTESmoke() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecOrigin;
	[[= ks::reflect::Net{} ]] int				m_nModelIndex;
	[[= ks::reflect::Net{} ]] float			m_fScale;
	[[= ks::reflect::Net{} ]] int				m_nFrameRate;
};

class CTESparks : public CTEParticleSystem
{
	[[= ks::reflect::NetTable{ .name = "DT_TESparks" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTESparks, CTEParticleSystem );
	DECLARE_CLIENTCLASS();

					CTESparks( void );
	~CTESparks() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );
	void	Precache_Impl( void );

	[[= ks::reflect::Net{} ]] int m_nMagnitude;
	[[= ks::reflect::Net{} ]] int m_nTrailLength;
	[[= ks::reflect::Net{} ]] Vector m_vecDir;
};

class CTESprite : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TESprite" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTESprite, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTESprite( void );
	~CTESprite() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecOrigin;
	[[= ks::reflect::Net{} ]] int				m_nModelIndex;
	[[= ks::reflect::Net{} ]] float			m_fScale;
	[[= ks::reflect::Net{} ]] int				m_nBrightness;
};

class CTESpriteSpray : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TESpriteSpray" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTESpriteSpray, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTESpriteSpray( void );
	~CTESpriteSpray() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecOrigin;
	[[= ks::reflect::Net{} ]] Vector			m_vecDirection;
	[[= ks::reflect::Net{} ]] int				m_nModelIndex;
	[[= ks::reflect::Net{} ]] int				m_nSpeed;
	[[= ks::reflect::Net{} ]] float			m_fNoise;
	[[= ks::reflect::Net{} ]] int				m_nCount;
};

class CTEWorldDecal : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEWorldDecal" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEWorldDecal, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTEWorldDecal( void );
	~CTEWorldDecal() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

	void	Precache_Impl( void );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecOrigin;
	[[= ks::reflect::Net{} ]] int				m_nIndex;
};

extern int g_nPlayerLogoProxyForPreviewKey;
struct DecalData_t
{
	ITexture* m_pTex;
	int m_nRarity;
	int m_nTintID;
	float m_flCreationTime;
};

class [[= MaterialProxyName{ .name = "PlayerLogo" } ]] CPlayerLogoProxy : public IMaterialProxy
{
public:
	CPlayerLogoProxy();

	bool Init_Impl( IMaterial* pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );
	// Run by Release before the proxy is deleted.
	void Release_Impl()
	{
		if ( m_pDefaultTexture )
		{
			m_pDefaultTexture->DecrementReferenceCount();
		}
	}

	IMaterial *GetMaterial_Impl();

	bool CanBeCalledAsync_Impl() const { return true; }

public:
	void OnLogoBindInternal( const DecalData_t& decalData, bool bPreviewMaterial );
	bool m_bInspectInModelPreviewWindow;
	bool m_bVertexLitMaterial;

public:
	IMaterialVar *m_pAlphaVar;
	IMaterialVar *m_pColorVar;
	IMaterialVar *m_pDetailBlendFactorVar;
	IMaterialVar *m_pBaseTextureVar;
	ITexture *m_pDefaultTexture;
};

class [[= MaterialProxyName{ .name = "PlayerLogoModelPreview" } ]] CPlayerLogoProxyForModelWeaponPreviewPanel : public CPlayerLogoProxy
{
public:
	CPlayerLogoProxyForModelWeaponPreviewPanel()
	{
		m_bInspectInModelPreviewWindow = true;
	}
	void OnBind_Impl( void *pC_BaseEntity )
	{
		CPlayerLogoProxy::OnBind_Impl( ( void * ) ( intp ) g_nPlayerLogoProxyForPreviewKey );
	}
};
