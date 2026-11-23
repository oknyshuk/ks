// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2008 Valve Corporation

module;
#include <stddef.h>
#include "client_class.h"
#include "model_types.h"
#include "reflect_recvtable.h"
#include "declare_class.h"
#include "reflect_annotations.h"
#include "edict.h"
#include "iclientrenderable.h"
#include "utils/common/scriplib.h"
#include "vcollide_parse.h"
#include "iclientunknown.h"
#include "materialsystem/imesh.h"
#include "tier2/resourceprecacher.h"
#include "vphysics_interface.h"
#include "cdll_client_int.h"
#include "cdll_int.h"
#include "eiface.h"
#include "localize/ilocalize.h"
#include "rocketui/rocketui.h"
#include "GameUI/IGameUI.h"
#include "reflect_predmap.h"
#include "igameevents.h"
#include "baseentity.h"
#include "bone_setup.h"
#include "con_nprint.h"
#include "globalvars_base.h"
#include "iclientnetworkable.h"
#include "posedebugger.h"
module ks.client:physicsprop;

import ks.core.basetypes;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.game.shareddefs;
import ks.game.gamemovement;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.game.mapentities_shared;
import ks.core.dbg;
import ks.core.platform;
import ks.core.random;
import ks.core.vprof;
import ks.math.mathlib;
import ks.tier1.keyvalues;
import ks.tier1.strtools;
import ks.tier1.interfaces;
import ks.tier1.vector_ops;
import ks.math.ssemath;
import ks.math.vplane;
import ks.core.color;
import ks.tier1.fmtstr;
import ks.tier1.iconvar;
import ks.tier1.map_ops;
import ks.tier1.playerid;
import ks.vstdlib.vstrtools;
import ks.core.types;
import ks.core.threadtools;
import :achievements_and_stats_interface;
import :entity;
import :entity_core;
import :entity_list;
import :game_system;
import :player;
import :precache;

// The entity classes of physicsprop.cpp (a partition, so the closed set of entity kinds can see them).

void RecvProxy_PlasmaScale( const CRecvProxyData *pData, void *pStruct, void *pOut );
inline constexpr int NUM_CHILD_FLAMES = 6;

void RecvProxy_PlasmaScaleTime( const CRecvProxyData *pData, void *pStruct, void *pOut );

class CPhysMagnet : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CPhysMagnet > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_PhysMagnet" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CPhysMagnet, CBaseAnimating );
public:
	DECLARE_CLIENTCLASS();

	CPhysMagnet();
	~CPhysMagnet() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );
	bool	GetShadowCastDirection_Impl( Vector *pDirection, ShadowType_t shadowType ) const;
	
public:
	// Data received from the server
	std::vector< int > m_aAttachedObjectsFromServer;

	// Private list of entities on the magnet
	std::vector< EHANDLE > m_aAttachedObjects;
};

class CPlasmaSprite : public CSprite
{
	[[no_unique_address]] ks::kind_stamp< CPlasmaSprite > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CPlasmaSprite();
	~CPlasmaSprite() noexcept;
private:
	DECLARE_CLASS( CPlasmaSprite, CSprite );

public:
	Vector	m_vecMoveDir;
};

class CPlasma : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CPlasma > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_Plasma" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLIENTCLASS();
	DECLARE_CLASS( CPlasma, CBaseEntity );

	CPlasma();
	~CPlasma() noexcept;

	bool	Simulate_Impl( void );

protected:
	void	Update( void );
	void	UpdateAnimation( void );
	void	UpdateScale( void );
	void	UpdateFlames( void );
	void	AddFlames( void );
	void	Start( void );
	
	float	GetFlickerScale( void );

//CBaseEntity
public:

	void	OnDataChanged_Impl( DataUpdateType_t updateType );
	bool	ShouldDraw_Impl();

//From the server
public:
	[[= ks::reflect::Net{} ]] float	m_flStartScale;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_PlasmaScale, ks::reflect::WireSide::Recv>{} ]] float	m_flScale;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_PlasmaScaleTime, ks::reflect::WireSide::Recv>{} ]] float	m_flScaleTime;
	[[= ks::reflect::Net{} ]] int		m_nFlags;
	[[= ks::reflect::Net{} ]] int		m_nPlasmaModelIndex;
	[[= ks::reflect::Net{} ]] int		m_nPlasmaModelIndex2;
	[[= ks::reflect::Net{} ]] int		m_nGlowModelIndex;

//Client-side only
public:
	float	m_flScaleRegister;
	float	m_flScaleStart;
	float	m_flScaleEnd;
	float	m_flScaleTimeStart;
	float	m_flScaleTimeEnd;

	VPlane	m_planeClip;
	bool	m_bClipTested;

protected:
	std::array< EmbeddedEntity< CPlasmaSprite >, NUM_CHILD_FLAMES >	m_entFlames;
	float				m_entFlameScales[NUM_CHILD_FLAMES];

	EmbeddedEntity< CSprite >	m_entGlow;
	float				m_flGlowScale;

	TimedEvent			m_tParticleSpawn;
	TimedEvent			m_tDecalSpawn;

private:
	CPlasma( const CPlasma & );
};

class CPixelVisibilityQuery
{
public:
	CPixelVisibilityQuery();
	~CPixelVisibilityQuery() noexcept;
	bool IsValid();
	bool IsForView( int nPlayerSlot, int viewID );
	bool IsActive();
	float GetFractionVisible( float fadeTimeInv );
	void IssueQuery( IMatRenderContext *pRenderContext, float proxySize, float proxyAspect, IMaterial *pMaterial, bool sizeIsScreenSpace );
	void IssueCountingQuery( IMatRenderContext *pRenderContext, float proxySize, float proxyAspect, IMaterial *pMaterial, bool sizeIsScreenSpace );
	void ResetOcclusionQueries();
	void SetView( int nPlayerSlot, int viewID ) 
	{
		// This is necessary since player slot is stored in 2 bits
		static_assert( MAX_SPLITSCREEN_PLAYERS <= 4 );

		contract_assert( nPlayerSlot >= 0 && nPlayerSlot < MAX_SPLITSCREEN_PLAYERS );
		m_viewID = viewID;	
		m_brightnessTarget = 0.0f;
		m_clipFraction = 1.0f;
		m_frameIssued = -1;
		m_failed = false;
		m_wasQueriedThisFrame = false;
		m_hasValidQueryResults = false;
		m_nPlayerSlot = nPlayerSlot;
	}

public:
	Vector							m_origin;
	int								m_frameIssued;
private:
	float							m_brightnessTarget;
	float							m_clipFraction;
	OcclusionQueryObjectHandle_t	m_queryHandle;
	OcclusionQueryObjectHandle_t	m_queryHandleCount;
	unsigned short					m_wasQueriedThisFrame : 1;
	unsigned short					m_failed : 1;
	unsigned short					m_hasValidQueryResults : 1;
	unsigned short					m_nPlayerSlot : 2;
	unsigned short					m_pad : 11;
	unsigned short					m_viewID;

	friend void PixelVisibility_ShiftVisibilityViews( int nPlayerSlot, int iSourceViewID, int iDestViewID ); //need direct access to private data to make shifting smooth
};

class CPixelVisSet
{
public:
	void Init( const pixelvis_queryparams_t &params );
	void MarkActive();
	bool IsActive();
	CPixelVisSet()
	{
		frameIssued = 0;
		serial = 0;
		sizeIsScreenSpace = false;
	}

public:
	float			proxySize;
	float			proxyAspect;
	float			fadeTimeInv;
	std::vector<unsigned short> queryList;	// indices into CPixelVisibilitySystem::m_queryList
	unsigned short	serial;
	bool			sizeIsScreenSpace;
private:
	int				frameIssued;
};

class CPixelVisibilitySystem : public CAutoGameSystem
{
public:
	
	// GameSystem: Level init, shutdown
	void LevelInitPreEntity_Impl();
	void LevelShutdownPostEntity_Impl();

	// locals
	CPixelVisibilitySystem();
	float GetFractionVisible( const pixelvis_queryparams_t &params, pixelvis_handle_t *queryHandle );
	void EndView();
	void EndScene();
	unsigned short FindQueryForView( CPixelVisSet *pSet, int nPlayerSlot, int viewID );
	unsigned short FindOrCreateQueryForView( CPixelVisSet *pSet, int nPlayerSlot, int viewID );

	void DeleteUnusedQueries( CPixelVisSet *pSet, bool bDeleteAll );
	void DeleteUnusedSets( bool bDeleteAll );
	void ShowQueries( bool show );
	unsigned short AllocQuery();
	unsigned short AllocSet();
	static constexpr unsigned short INVALID_QUERY = 0xFFFF;
	CPixelVisSet *FindOrCreatePixelVisSet( const pixelvis_queryparams_t &params, pixelvis_handle_t *queryHandle );
	bool SupportsOcclusion() { return m_hwCanTestGlows; }
	void DebugInfo()
	{
		Msg("Pixel vis system using %d sets total (%d in free list), %d queries total (%d in free list)\n", 
			(int)m_setList.size(), (int)m_freeSetsList.size(), (int)m_queryList.size(), (int)m_freeQueriesList.size() );
	}

private:
	void FreeActiveSet( size_t activeIndex );

	// Pools never shrink before level shutdown: queries keep their occlusion query objects, sets their serials.
	// Deques so elements never move; an index is a node.
	std::deque< CPixelVisSet >	m_setList;
	std::deque< CPixelVisibilityQuery > m_queryList;
	std::vector< unsigned short > m_freeQueriesList;
	std::vector< unsigned short > m_activeSetsList;
	std::vector< unsigned short > m_freeSetsList;

	IMaterial	*m_pProxyMaterial;
	IMaterial	*m_pDrawMaterial;
	bool		m_hwCanTestGlows;
	bool		m_drawQueries;

	friend void PixelVisibility_ShiftVisibilityViews( int nPlayerSlot, int iSourceViewID, int iDestViewID ); //need direct access to private data to make shifting smooth
};

class CTraceFilterGlow : public CTraceFilterSimple
{
public:
	DECLARE_CLASS( CTraceFilterGlow, CTraceFilterSimple );
	
	CTraceFilterGlow( const IHandleEntity *passentity, int collisionGroup );
	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		IClientUnknown *pUnk = (IClientUnknown*)pHandleEntity;
		ICollideable *pCollide = pUnk->GetCollideable();
		if ( pCollide->GetSolid() != SOLID_VPHYSICS && pCollide->GetSolid() != SOLID_BSP )
			return false;
		return BaseClass::ShouldHitEntity( pHandleEntity, contentsMask );
	}
};
