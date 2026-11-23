// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2013 Valve Corporation
// Copyright (c) 2026 oknyshuk

module;
#include "collisionutils.h"
#include "edict.h"
#include "engine/IEngineSound.h"
#include "tier2/resourceprecacher.h"
#include "cdll_client_int.h"
#include "filesystem.h"
#include "materialsystem/imaterialsystem.h"
#include "cmodel.h"
#include "dt_recv.h"
#include "iclientrenderable.h"
#include "vphysics_interface.h"
#include "worldsize.h"
#include "reflect_predmap.h"
#include "reflect_recvtable.h"
#include "dt_send.h"
#include "engine/ICollideable.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "predictable_entity.h"
#include "client_class.h"
#include "declare_class.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialproxy.h"
#include "materialsystem/imaterialvar.h"
#include "imaterialproxydict.h"
#include "materialsystem/icustommaterial.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "mathlib/camera.h"
module ks.client:clientsideeffects;

import ks.core.dbg;
import ks.core.vprof;
import ks.platform;
import ks.core.basetypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.types;
import ks.tier1.iconvar;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.strtools;
import ks.core.numeric;
import ks.core.platform;
import ks.core.threadtools;
import ks.core.tslist;
import ks.math.aabb;
import ks.math.ssemath;
import ks.math.vmatrix;
import ks.math.transform;
import ks.tier1.vector_ops;
import ks.math.vector4d;
import ks.math.volumeculler;
import ks.math.vplane;
import ks.tier1.exprevaluator;
import :achievements_and_stats_interface;
import :core_types;
import :effects;
import :entity_core;
import :game_system;
import :precache;
import :triggers;

// The entity classes of clientsideeffects.cpp (a partition, so the closed set of entity kinds can see them).

class CColorCorrectionVolume : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CColorCorrectionVolume > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_ColorCorrectionVolume" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CColorCorrectionVolume, CBaseTrigger );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

	CColorCorrectionVolume();
	~CColorCorrectionVolume() noexcept;

	void OnDataChanged_Impl(DataUpdateType_t updateType);
	bool ShouldDraw_Impl();

	void Update( CBasePlayer *pPlayer, float ccScale );

	void StartTouch_Impl( CBaseEntity *pOther );
	void EndTouch_Impl( CBaseEntity *pOther );

private:
	float	m_LastEnterWeight;
	float	m_LastEnterTime;

	float	m_LastExitWeight;
	float	m_LastExitTime;
	[[= ks::reflect::Net{} ]] bool	m_bEnabled;
	[[= ks::reflect::Net{} ]] float	m_MaxWeight;
	[[= ks::reflect::Net{} ]] float	m_FadeDuration;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] float	m_Weight;
	[[= ks::reflect::Net{} ]] char	m_lookupFilename[MAX_PATH];

	ClientCCHandle_t m_CCHandle;
};

class [[= MaterialProxyName{ .name = "ConVar" } ]] CConVarMaterialProxy: public IMaterialProxy
{
public:
	CConVarMaterialProxy()
	: m_pResult( nullptr ),
	  m_conVarRef( "", true )
	{
	}

	~CConVarMaterialProxy()
	{
	}

	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues )
	{
		const char *pResult = pKeyValues->GetString( "resultVar" );
		if ( !pResult )
			return false;

		bool found;
		m_pResult = pMaterial->FindVar( pResult, &found );
		if ( !found )
		{
			m_pResult = nullptr;
			return false;
		}

		if ( !V_stricmp( pResult, "$alpha" ) )
		{
			pMaterial->SetMaterialVarFlag( MATERIAL_VAR_ALPHA_MODIFIED_BY_PROXY, true );
		}

		pResult = pKeyValues->GetString( "convar" );
		if( !pResult )
		{
			return false;
		}

		m_conVarRef.Init( pResult, false );
		if ( !m_conVarRef.IsValid() )
		{
			return false;
		}

		return true;
	}

	void OnBind_Impl( void* )
	{
		switch( m_pResult->GetType() )
		{
		case MATERIAL_VAR_TYPE_VECTOR:
			{
				float f = m_conVarRef.GetFloat();
				Vector4D vec( f, f, f, f );
				m_pResult->SetVecValue( vec.Base(), m_pResult->VectorSize() );
			}
			break;

		case MATERIAL_VAR_TYPE_INT:
			m_pResult->SetIntValue( m_conVarRef.GetInt() );
			break;

		case MATERIAL_VAR_TYPE_FLOAT:
		default:
			m_pResult->SetFloatValue( m_conVarRef.GetFloat() );
			break;
		}
	}

	IMaterial *GetMaterial_Impl()
	{
		return m_pResult->GetOwningMaterial();
	}

public:
	IMaterialVar *m_pResult;
	ConVarRef m_conVarRef;
};

class [[= MaterialProxyName{ .name = "Cycle" } ]] CCycleMaterialProxy: public CEntityMaterialProxy
{
public:
	CCycleMaterialProxy()
	{
		m_pMaterial = nullptr;
		m_pResult = nullptr;
		m_bEaseIn = false;
		m_bEaseOut = false;
		m_fStart = 0.0f;
		m_fEnd = 1.0f;
	}
	~CCycleMaterialProxy()
	{
	}
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues )
	{
		m_pMaterial = pMaterial;

		const char *pResult = pKeyValues->GetString( "resultVar", nullptr  );
		if ( !pResult )
			return false;

		bool found;
		m_pResult = m_pMaterial->FindVar( pResult, &found );
		if ( !found )
		{
			m_pResult = nullptr;
			return false;
		}

		if ( !V_stricmp( pResult, "$alpha" ) )
		{
			pMaterial->SetMaterialVarFlag( MATERIAL_VAR_ALPHA_MODIFIED_BY_PROXY, true );
		}

		pResult = pKeyValues->GetString( "easein", nullptr );
		if( pResult && V_atoi( pResult ) != 0 )
		{
			m_bEaseIn = true;
		}

		pResult = pKeyValues->GetString( "easeout", nullptr );
		if( pResult && V_atoi( pResult ) != 0 )
		{
			m_bEaseOut = true;
		}

		pResult = pKeyValues->GetString( "start", nullptr );
		if( pResult )
		{
			m_fStart = V_atof( pResult );
		}

		pResult = pKeyValues->GetString( "end", nullptr );
		if( pResult )
		{
			m_fEnd = V_atof( pResult );
		}

		return true;
	}
	void OnBindEntity_Impl( CBaseEntity *pC_BaseEntity )
	{
		CBaseAnimating *pBaseAnimating = pC_BaseEntity ? pC_BaseEntity->GetBaseAnimating() : nullptr;
		if ( pBaseAnimating )
		{
			float fCycle = pBaseAnimating->GetCycle();
			float f = RemapValClamped( fCycle, m_fStart, m_fEnd, 0.0f, 1.0f );
			if ( m_bEaseIn && m_bEaseOut )
			{
				f = SimpleSpline( f );
			}
			else if ( m_bEaseIn )
			{
				f = std::sin( std::numbers::pi * f * 0.5f );
			}
			else if ( m_bEaseOut )
			{
				f = 1.0f - std::sin( std::numbers::pi * f * 0.5f + 0.5f * std::numbers::pi );
			}
			
			MaterialVarType_t resultType;
			int vecSize;
			ComputeResultType( resultType, vecSize );

			switch( resultType )
			{
			case MATERIAL_VAR_TYPE_VECTOR:
				{
					Vector4D vec( f, f, f, f );
					m_pResult->SetVecValue( vec.Base(), vecSize );
				}
				break;

			case MATERIAL_VAR_TYPE_FLOAT:
			case MATERIAL_VAR_TYPE_INT:
			default:
				m_pResult->SetFloatValue( f );
				break;
			}
		}
	}
	IMaterial *GetMaterial_Impl()
	{
		return m_pMaterial;
	}

	void ComputeResultType( MaterialVarType_t& resultType, int& vecSize )
	{
		vecSize = 1;
		resultType = m_pResult->GetType();
		if (resultType == MATERIAL_VAR_TYPE_VECTOR)
		{
			vecSize = m_pResult->VectorSize();
		}
	}

public:
	IMaterial *m_pMaterial;
	IMaterialVar *m_pResult;
	bool m_bEaseIn;
	bool m_bEaseOut;
	float m_fStart;
	float m_fEnd;
};

class CBulletWhizTimer : public CAutoGameSystem
{
public:
	CBulletWhizTimer( char const *name );

	void LevelInitPreEntity_Impl()
	{
		m_nextWhizTime = 0;
	}

	float	m_nextWhizTime;
};

class CDirtySpatialPartitionEntityList : public CAutoGameSystem
{
public:
	CDirtySpatialPartitionEntityList( char const *name );

	// Members of IGameSystem
	bool Init_Impl();
	void Shutdown_Impl();
	void LevelShutdownPostEntity_Impl();

	// Members of IPartitionQueryCallback
	void OnPreQuery( SpatialPartitionListMask_t listMask );
	void OnPostQuery( SpatialPartitionListMask_t listMask );

	void AddEntity( CBaseEntity *pEntity );
	
	~CDirtySpatialPartitionEntityList() noexcept;
	void LockPartitionForRead()
	{
		int nThreadId = g_nThreadID;
		if ( m_nReadLockCount[nThreadId] == 0 )
		{
			m_partitionMutex.lock_shared();
		}
		m_nReadLockCount[nThreadId]++;
	}
	void UnlockPartitionForRead()
	{
		int nThreadId = g_nThreadID;
		m_nReadLockCount[nThreadId]--;
		if ( m_nReadLockCount[nThreadId] == 0 )
		{
			m_partitionMutex.unlock_shared();
		}
	}

private:
	CTSListWithFreeList<CBaseHandle> m_DirtyEntities;
	std::shared_mutex	 m_partitionMutex;
	int			 m_partitionWriteId;
	int m_nReadLockCount[MAX_THREADS_SUPPORTED];
};
