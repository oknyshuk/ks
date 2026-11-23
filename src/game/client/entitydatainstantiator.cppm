// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "client_class.h"
#include "declare_class.h"
#include "reflect_annotations.h"
#include "vphysics_interface.h"
#include "engine/ivmodelinfo.h"
// headers the original (pre-split) context of these declarations included
#include "activitylist.h"
#include "animation.h"
#include "bittools.h"
#include "worldsize.h"
#include "shareddefs.h"
#include "engine/IEngineSound.h"
#include "engine/IEngineTrace.h"
#include "iclientalphaproperty.h"
#include "icliententity.h"
#include "irecipientfilter.h"
#include "mouthinfo.h"
#include "networkvar.h"
#include "soundinfo.h"
#include "toolframework/itoolentity.h"
#include "utils/common/scriplib.h"
#include "vcollide_parse.h"
#include "vscript/ivscript.h"
#include "baseentity.h"
#include "cdll_client_int.h"
#include "predictable_entity.h"
#include "vscript_game.h"
#include "ispatialpartition.h"
#include "view_shared.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "entity_mixins.h"

module ks.client:entitydatainstantiator;

import std;
import ks.tier1.closed_set;
import ks.core.basetypes;
import ks.platform;
import ks.tier1.strtools;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.tier1.intrusive_ptr;
import ks.tier1.reflect_wirevar;
import ks.tier1.tracked_ref;
import :entity_core;
import :particles;


// This is the hash key type, but it could just as easily be and int or void *

//-----------------------------------------------------------------------------
// Purpose: The data objects of type T attached to entities. CDataObjectAccessSystem (physics.cppm)
// holds one per data type, in a std::variant over the types.
//-----------------------------------------------------------------------------
template <class T>
class CEntityDataInstantiator
{
public:
	CEntityDataInstantiator()
	{
		m_HashTable.reserve( 64 );
	}

	void *GetDataObject( const CBaseEntity *instance )
	{
		auto it = m_HashTable.find( instance );
		if ( it != m_HashTable.end() )
		{
			return (void *)it->second.get();
		}

		return nullptr;
	}

	void *CreateDataObject( const CBaseEntity *instance )
	{
		// Create it if not already present
		auto [it, bInserted] = m_HashTable.try_emplace( instance );
		if ( bInserted )
		{
			it->second = std::make_unique<T>();

			// Zero-fill legacy POD data objects; types owning resources construct themselves
			if constexpr ( std::is_trivially_destructible_v<T> )
				V_memset( it->second.get(), 0, sizeof( T ) );
		}

		return (void *)it->second.get();
	}

	void DestroyDataObject( const CBaseEntity *instance )
	{
		m_HashTable.erase( instance );
	}

private:
	std::unordered_map< const CBaseEntity *, std::unique_ptr< T > > m_HashTable;
};


using namespace ::ks::reflect;

//-----------------------------------------------------------------------------
// Entity Dissolve, client-side implementation
//-----------------------------------------------------------------------------
class CEntityDissolve : public CBaseEntity, public IMotionEvent
{
	[[no_unique_address]] ks::kind_stamp< CEntityDissolve > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_EntityDissolve" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLIENTCLASS();
	DECLARE_CLASS( CEntityDissolve, CBaseEntity );

	CEntityDissolve( void );
	// gcc ice: define out of line (dummyproxy.cpp). An implicit destructor instantiates
	// ~ks::intrusive_ptr<CSimpleEmitter> here, and GCC 17 then writes a module record its lazy reader
	// cannot load ("failed to read compiled module cluster").
	~CEntityDissolve() noexcept;

	// Inherited from CBaseEntity
	void	GetRenderBounds_Impl( Vector& theMins, Vector& theMaxs );
	int		DrawModel_Impl( int flags, const RenderableInstance_t &instance );
	bool	ShouldDraw_Impl() { return true; }
	void	OnDataChanged_Impl( DataUpdateType_t updateType );
	void	UpdateOnRemove_Impl( void );

	// Inherited from IMotionEvent
	simresult_e	Simulate( IPhysicsMotionController *pController, IPhysicsObject *pObject, float deltaTime, Vector &linear, AngularImpulse &angular );
	
	void			SetupEmitter( void );

	void			ClientThink_Impl( void );

	void			SetServerLinkState( bool state ) { m_bLinkedToServerEnt = state; }

	[[= ks::reflect::As{ FIELD_TIME } ]] [[= ks::reflect::Net{} ]] float m_flStartTime;
	[[= ks::reflect::Net{} ]] float	m_flFadeOutStart;
	[[= ks::reflect::Net{} ]] float	m_flFadeOutLength;
	[[= ks::reflect::Net{} ]] float	m_flFadeOutModelStart;
	[[= ks::reflect::Net{} ]] float	m_flFadeOutModelLength;
	[[= ks::reflect::Net{} ]] float	m_flFadeInStart;
	[[= ks::reflect::Net{} ]] float	m_flFadeInLength;
	[[= ks::reflect::Net{} ]] int	m_nDissolveType;
	float   m_flNextSparkTime;

	[[= ks::reflect::Net{} ]] Vector	m_vDissolverOrigin;
	[[= ks::reflect::Net{} ]] int	m_nMagnitude;

	bool	m_bCoreExplode;

protected:

	float GetFadeInPercentage( void );		// Fade in amount (entity fading to black)
	float GetFadeOutPercentage( void );		// Fade out amount (particles fading away)
	float GetModelFadeOutPercentage( void );// Mode fade out amount

	// Compute the bounding box's center, size, and basis
	void ComputeRenderInfo( mstudiobbox_t *pHitBox, const matrix3x4_t &hitboxToWorld, 
								Vector *pVecAbsOrigin, Vector *pXVec, Vector *pYVec );
	void BuildTeslaEffect( mstudiobbox_t *pHitBox, const matrix3x4_t &hitboxToWorld, bool bRandom, float flYawOffset );

	void DoSparks( mstudiohitboxset_t *set, matrix3x4_t *hitboxbones[MAXSTUDIOBONES] );

private:

	ks::intrusive_ptr<CSimpleEmitter>	m_pEmitter;

	bool	m_bLinkedToServerEnt;
	IPhysicsMotionController	*m_pController;
};


using namespace ::ks::reflect;


//
// Entity flame, client-side implementation
//

class CEntityFlame : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEntityFlame > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_EntityFlame" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLIENTCLASS();
	DECLARE_CLASS( CEntityFlame, CBaseEntity );

	CEntityFlame( void );
	~CEntityFlame() noexcept;

	bool	Simulate_Impl( void );
	void	UpdateOnRemove_Impl( void );
	void	OnDataChanged_Impl( DataUpdateType_t updateType );
	void	ClientThink_Impl( void );

	[[= ks::reflect::Net{} ]] EHANDLE	m_hEntAttached;		// The entity that we are burning (attached to).

private:
	void	CreateEffect( void );
	void	StopEffect( void );

	ks::tracked_ref<CNewParticleEffect> m_hEffect;
	EHANDLE				m_hOldAttached;
	[[= ks::reflect::Net{} ]] bool				m_bCheapEffect;
};


using namespace ::ks::reflect;

struct EntityFreezingHitboxBlobData_t
{
	std::vector< Vector > m_vPoints;
};

//-----------------------------------------------------------------------------
// Entity Dissolve, client-side implementation
//-----------------------------------------------------------------------------
class CEntityFreezing : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEntityFreezing > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CEntityFreezing();
	~CEntityFreezing() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_EntityFreezing" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLIENTCLASS();
	DECLARE_CLASS( CEntityFreezing, CBaseEntity );

	void	GetRenderBounds_Impl( Vector& theMins, Vector& theMaxs );
	RenderableTranslucencyType_t ComputeTranslucencyType_Impl( );
	int		DrawModel_Impl( int flags, const RenderableInstance_t &instance );
	bool	ShouldDraw_Impl() { return true; }
	void	OnDataChanged_Impl( DataUpdateType_t updateType );

	void			ClientThink_Impl( void );

private:
	[[= ks::reflect::Net{} ]] Vector	m_vFreezingOrigin;
	[[= ks::reflect::Net{} ]] float	m_flFrozenPerHitbox[ 50 ];
	[[= ks::reflect::Net{} ]] float	m_flFrozen;
	[[= ks::reflect::Net{} ]] bool	m_bFinishFreezing;

	std::vector< EntityFreezingHitboxBlobData_t > m_HitboxBlobData;
};
