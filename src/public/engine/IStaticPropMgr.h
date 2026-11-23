#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import std;
import ks.core.basetypes;
import ks.tier1.byte_reader;
#include "basehandle.h"

//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
struct vcollide_t;
struct Ray_t;
class IClientRenderable;
class CGameTrace;
typedef CGameTrace trace_t;
#include "vcollide_parse.h"
class IPhysicsEnvironment;
class ICollideable;
struct RenderableInstance_t;
struct model_t;
struct StaticPropLeafLump_t;
class CStaticProp;
struct LightCacheHandle_t__;
using LightCacheHandle_t = LightCacheHandle_t__ *;


//-----------------------------------------------------------------------------
// Interface versions for static props
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Interface for static props
//-----------------------------------------------------------------------------
class IStaticPropMgr
{
public:
	// Create physics representations of props
	void	CreateVPhysicsRepresentations( IPhysicsEnvironment *physenv, IVPhysicsKeyHandler pDefaults, void *pGameData );

	// Purpose: Trace a ray against the specified static Prop. Returns point of intersection in trace_t
	void	TraceRayAgainstStaticProp( const Ray_t& ray, int staticPropIndex, trace_t& tr );

	// Is a base handle a static prop?
	bool	IsStaticProp( IHandleEntity *pHandleEntity ) const;
	bool	IsStaticProp( CBaseHandle handle ) const;

	// returns a collideable interface to static props
	ICollideable *GetStaticPropByIndex( int propIndex );

	// Adds decals to static props, returns point of decal in trace_t
	void	AddDecalToStaticProp( const Vector& rayStart, const Vector& rayEnd,
		int staticPropIndex, int decalIndex, bool doTrace, trace_t& tr, void *pvProxyUserData = nullptr, const Vector* saxis = nullptr, int nAdditionalDecalFlags = 0 );

	// Adds/removes shadows from static props
	void	AddShadowToStaticProp( unsigned short shadowHandle, IClientRenderable* pRenderable );
	void	RemoveAllShadowsFromStaticProp( IClientRenderable* pRenderable );

	// Gets the lighting + material color of a static prop
	void	GetStaticPropMaterialColorAndLighting( trace_t* pTrace,
		int staticPropIndex, Vector& lighting, Vector& matColor );

	//Changes made specifically to support the Portal mod (smack Dave Kircher if something breaks) (Added separately to both client and server to not mess with versioning)
	//===================================================================
	void GetAllStaticProps( std::vector< ICollideable * > *pOutput ); //testing function that will eventually be removed
	void GetAllStaticPropsInAABB( const Vector &vMins, const Vector &vMaxs, std::vector< ICollideable * > *pOutput ); //get all static props that exist wholly or partially in an AABB
	void GetAllStaticPropsInOBB( const Vector &ptOrigin, const Vector &vExtent1, const Vector &vExtent2, const Vector &vExtent3, std::vector< ICollideable * > *pOutput ); //get all static props that exist wholly or partially in an OBB
	//===================================================================

	void DrawStaticProps( IClientRenderable **pProps, const RenderableInstance_t *pInstances, int count, bool bShadowDepth, bool drawVCollideWireframe );

	// Returns the lighting origins of a number of static props
	void GetLightingOrigins( Vector *pLightingOrigins, int nOriginStride, int nCount, IClientRenderable **ppRenderable, int nRenderableStride ); 

	// Engine-internal
	IStaticPropMgr();
	~IStaticPropMgr();
	IStaticPropMgr( const IStaticPropMgr& ) = delete;
	IStaticPropMgr& operator=( const IStaticPropMgr& ) = delete;

	bool Init();
	void Shutdown();
	void LevelInit();
	void LevelInitClient();
	void LevelShutdown();
	void LevelShutdownClient();
	bool IsPropInPVS( IHandleEntity *pHandleEntity, const byte *pVis ) const;
	void DisableCSMRenderingForStaticProp( int staticPropIndex );
	ICollideable *GetStaticProp( IHandleEntity *pHandleEntity );
	void RecomputeStaticLighting( );
	LightCacheHandle_t GetLightCacheHandleForStaticProp( IHandleEntity *pHandleEntity );
	bool IsStaticProp_Inline( IHandleEntity *pHandleEntity ) const;
	int GetStaticPropIndex( IHandleEntity *pHandleEntity ) const;
	void ConfigureSystemLevel( int nCPULevel, int nGPULevel );
	void RestoreStaticProps();

	const Vector &ViewOrigin() const { return m_vecLastViewOrigin; }

	void DrawStaticProps_Slow( IClientRenderable **pProps, const RenderableInstance_t *pInstances, int count, bool bShadowDepth, bool drawVCollideWireframe );
	void DrawStaticProps_Fast( IClientRenderable **pProps, const RenderableInstance_t *pInstances, int count, bool bShadowDepth );
	void DrawStaticProps_FastPipeline( IClientRenderable **pProps, const RenderableInstance_t *pInstances, int count, bool bShadowDepth );

	void OutputLevelStats( void );
	void PrecacheLighting();
	void UpdatePropVisibility( int nCPULevel, int nGPULevel );

	int HandleEntityToIndex( IHandleEntity *pHandleEntity ) const;

private:
	// Methods associated with unserializing static props
	void UnserializeModelDict( ks::byte_reader& buf );
	void UnserializeLeafList( ks::byte_reader& buf );
	void UnserializeModels( ks::byte_reader& buf );
	void UnserializeStaticProps();

	// The list of all static props (CStaticProp is defined in staticpropmgr.cpp, where these are used)
	std::vector< model_t * >			m_StaticPropDict;
	std::vector< CStaticProp >		m_StaticProps;	// sized once per level; see CStaticProp
	std::vector< StaticPropLeafLump_t > m_StaticPropLeaves;

	bool							m_bLevelInitialized;
	bool							m_bClientInitialized;
	Vector							m_vecLastViewOrigin;
	float							m_flLastViewFactor;

	int								m_nLastCPULevel;
	int								m_nLastGPULevel;

};

// One object serves both sides of the engine: the client and the server game code use the same class.
using IStaticPropMgrClient = IStaticPropMgr;
using IStaticPropMgrServer = IStaticPropMgr;
