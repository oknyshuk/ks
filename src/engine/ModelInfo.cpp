// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.basetypes;
import ks.core.dbg;
import ks.core.platform;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.lightdesc;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.exprevaluator;
import ks.tier1.filename_table;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.map_ops;
import ks.tier1.strtools;
import ks.tier1.text_writer;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.tier1.vector_ops;
#include "engine/ivmodelinfo.h"
import std;
#include "filesystem.h"
#include "gl_model_private.h"
#include "modelloader.h"
#include "l_studio.h"
#include "cmodel_engine.h"
#include "server.h"
#include "r_local.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imaterial.h"
#include "lightcache.h"
#include "istudiorender.h"
#include "client.h"
#include "gl_rsurf.h"
#include "networkstringtable.h"

//-----------------------------------------------------------------------------
// Gets the lighting center
//-----------------------------------------------------------------------------
static void R_StudioGetLightingCenter( IClientRenderable *pRenderable, studiohdr_t* pStudioHdr, const Vector& origin,
								const QAngle &angles, Vector* pLightingOrigin )
{
	contract_assert( pLightingOrigin );
	matrix3x4_t matrix;
	AngleMatrix( angles, origin, matrix );
	R_ComputeLightingOrigin( pRenderable, pStudioHdr, matrix, *pLightingOrigin );
}

static int R_StudioBodyVariations( studiohdr_t *pstudiohdr )
{
	mstudiobodyparts_t *pbodypart;
	int i, count;

	if ( !pstudiohdr )
		return 0;

	count = 1;
	pbodypart = pstudiohdr->pBodypart( 0 );

	// Each body part has nummodels variations so there are as many total variations as there
	// are in a matrix of each part by each other part
	for ( i = 0; i < pstudiohdr->numbodyparts; i++ )
	{
		count = count * pbodypart[i].nummodels;
	}
	return count;
}

static int ModelFrameCount( model_t *model )
{
	int count = 1;

	if ( !model )
		return count;

	if ( model->type == mod_sprite )
	{
		return model->sprite.numframes;
	}
	else if ( model->type == mod_studio )
	{
		count = R_StudioBodyVariations( ( studiohdr_t * )modelloader->GetExtraData( model ) );
	}

	if ( count < 1 )
		count = 1;
	
	return count;
}



//-----------------------------------------------------------------------------
// shared implementation of IVModelInfo
//-----------------------------------------------------------------------------
int IVModelInfo::GetSurfacepropsForVirtualTerrain( int index ) { return CM_SurfacepropsForDisp(index); }

MDLHandle_t IVModelInfo::GetCacheHandle( const model_t *model ) const { return ( model->type == mod_studio ) ? model->studio : MDLHANDLE_INVALID; }

void IVModelInfo::GrowNetworkedDynamicModels( int netidx )
{
	if ( std::ssize( m_NetworkedDynamicModels ) <= netidx )
		m_NetworkedDynamicModels.resize( netidx + 1, nullptr );
}

const model_t *IVModelInfo::FindOrLoadModel( const char *name ) const
{
	// find the cached model from the server or client
	const model_t *pModel = GetModel( GetModelIndex( name ) );
	if ( pModel )
		return pModel;

	// load the model
	return modelloader->GetModelForName( name, IModelLoader::FMODELLOADER_CLIENTDLL );
}

const char *IVModelInfo::GetModelName( const model_t *pModel ) const
{
	if ( !pModel )
	{
		return "?";
	}

	return modelloader->GetName( pModel );
}

void IVModelInfo::GetModelBounds( const model_t *model, Vector& mins, Vector& maxs ) const
{
	VectorCopy( model->mins, mins );
	VectorCopy( model->maxs, maxs );
}

void IVModelInfo::GetModelRenderBounds( const model_t *model, Vector& mins, Vector& maxs ) const
{
	if (!model)
	{
		mins.Init(0,0,0);
		maxs.Init(0,0,0);
		return;
	}

	switch( model->type )
	{
	case mod_studio:
		{
			studiohdr_t *pStudioHdr = ( studiohdr_t * )modelloader->GetExtraData( (model_t*)model );
			contract_assert( pStudioHdr );

			// NOTE: We're not looking at the sequence box here, although we could
			if (!VectorCompare( vec3_origin, pStudioHdr->view_bbmin ) || !VectorCompare( vec3_origin, pStudioHdr->view_bbmax ))
			{
				// clipping bounding box
				VectorCopy ( pStudioHdr->view_bbmin, mins);
				VectorCopy ( pStudioHdr->view_bbmax, maxs);
			}
			else
			{
				// movement bounding box
				VectorCopy ( pStudioHdr->hull_min, mins);
				VectorCopy ( pStudioHdr->hull_max, maxs);
			}
		}
		break;

	case mod_brush:
		VectorCopy( model->mins, mins );
		VectorCopy( model->maxs, maxs );
		break;

	default:
		mins.Init( 0, 0, 0 );
		maxs.Init( 0, 0, 0 );
		break;
	}
}

int IVModelInfo::GetModelSpriteWidth( const model_t *model ) const
{
	// We must be a sprite to make this query
	if ( model->type != mod_sprite )
		return 0;

	return model->sprite.width;
}

int IVModelInfo::GetModelSpriteHeight( const model_t *model ) const
{
	// We must be a sprite to make this query
	if ( model->type != mod_sprite )
		return 0;

	return model->sprite.height;
}

int IVModelInfo::GetModelFrameCount( const model_t *model ) const
{
	return ModelFrameCount( ( model_t *)model );
}

int IVModelInfo::GetModelType( const model_t *model ) const
{
	return model ? model->type : -1;
}

void *IVModelInfo::GetModelExtraData( const model_t *model )
{
	return modelloader->GetExtraData( (model_t *)model );
}


//-----------------------------------------------------------------------------
// Purpose: Translate "cache" pointer into model_t, or lookup model by name
//-----------------------------------------------------------------------------
const studiohdr_t *IVModelInfo::FindModel( const studiohdr_t *pStudioHdr, void **cache, char const *modelname ) const
{
	const model_t *model = (model_t *)*cache;

	if (!model)
	{
		// FIXME: what do I pass in here?
		model = modelloader->GetModelForName( modelname, IModelLoader::FMODELLOADER_SERVER );
		*cache = (void *)model;
	}

	return (const studiohdr_t *)modelloader->GetExtraData( (model_t *)model );
}


//-----------------------------------------------------------------------------
// Purpose: Translate "cache" pointer into model_t
//-----------------------------------------------------------------------------
const studiohdr_t *IVModelInfo::FindModel( void *cache ) const
{
  return g_pMDLCache->GetStudioHdr( VoidPtrToMDLHandle( cache ) );
}


//-----------------------------------------------------------------------------
// Purpose: Return virtualmodel_t block associated with model_t
//-----------------------------------------------------------------------------
virtualmodel_t *IVModelInfo::GetVirtualModel( const studiohdr_t *pStudioHdr ) const
{
	MDLHandle_t handle = VoidPtrToMDLHandle( pStudioHdr->VirtualModel() );
	return g_pMDLCache->GetVirtualModelFast( pStudioHdr, handle );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
byte *IVModelInfo::GetAnimBlock( const studiohdr_t *pStudioHdr, int nBlock, bool bPreloadIfMissing ) const
{
	MDLHandle_t handle = VoidPtrToMDLHandle( pStudioHdr->VirtualModel() );
	return g_pMDLCache->GetAnimBlock( handle, nBlock, bPreloadIfMissing );
}

//-----------------------------------------------------------------------------
// Purpose: Indicates if hte anim block has been preloaded.
//-----------------------------------------------------------------------------
bool IVModelInfo::HasAnimBlockBeenPreloaded( const studiohdr_t *pStudioHdr, int nBlock ) const
{
	MDLHandle_t handle = VoidPtrToMDLHandle( pStudioHdr->VirtualModel() );
	return g_pMDLCache->HasAnimBlockBeenPreloaded( handle, nBlock );
}

int IVModelInfo::GetAutoplayList( const studiohdr_t *pStudioHdr, unsigned short **pAutoplayList ) const
{
	MDLHandle_t handle = VoidPtrToMDLHandle( pStudioHdr->VirtualModel() );
	return g_pMDLCache->GetAutoplayList( handle, pAutoplayList );
}


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
bool IVModelInfo::ModelHasMaterialProxy( const model_t *model ) const
{
	// Should we add skin & model to this function like IsUsingFBTexture()?
	return (model && (model->flags & MODELFLAG_MATERIALPROXY));
}

bool IVModelInfo::IsTranslucent( const model_t *model ) const
{
	return (model && (model->flags & MODELFLAG_TRANSLUCENT));
}

bool IVModelInfo::IsModelVertexLit( const model_t *model ) const
{
	// Should we add skin & model to this function like IsUsingFBTexture()?
	return (model && (model->flags & MODELFLAG_VERTEXLIT));
}

bool IVModelInfo::UsesEnvCubemap( const model_t *model ) const
{
	return (model && (model->flags & MODELFLAG_STUDIOHDR_USES_ENV_CUBEMAP ));
}

bool IVModelInfo::UsesStaticLighting( const model_t *model ) const
{
	if ( !model || ( model->type != mod_studio ) )
		return false;

	static ConVarRef r_staticlight_streams("r_staticlight_streams");

	bool bIsStaticProp = ( model->flags & MODELFLAG_STUDIOHDR_IS_STATIC_PROP ) != 0;
	if ( !bIsStaticProp )
		return false;

	bool bUsesBumpMapping = ( model->flags & MODELFLAG_STUDIOHDR_USES_BUMPMAPPING ) != 0;
	int numLightingComponents = r_staticlight_streams.GetInt();

	// statlight_mode 2 => ignore 3 color streams, revert to non-statically lit for bump mapped props (dynamic lighting only)
	static ConVarRef r_staticlight_mode("r_staticlight_mode");
	bool bEnableStaticLight3 = r_staticlight_mode.GetInt() != 2;

	return ( !bUsesBumpMapping || ((numLightingComponents > 1) && bEnableStaticLight3 ) );
}


bool IVModelInfo::IsTranslucentTwoPass( const model_t *model ) const
{
	return (model && (model->flags & MODELFLAG_TRANSLUCENT_TWOPASS));
}

bool IVModelInfo::IsUsingFBTexture( const model_t *model, int nSkin, int nBody, void /*IClientRenderable*/ *pClientRenderable ) const
{
	bool bMightUseFbTextureThisFrame = (model && (model->flags & MODELFLAG_STUDIOHDR_USES_FB_TEXTURE));

	if ( bMightUseFbTextureThisFrame )
	{
		// Check each material's NeedsPowerOfTwoFrameBufferTexture() virtual func
		switch( model->type )
		{
			case mod_brush:
			{
				for (int i = 0; i < model->brush.nummodelsurfaces; ++i)
				{
					SurfaceHandle_t surfID = SurfaceHandleFromIndex( model->brush.firstmodelsurface+i, model->brush.pShared );
					IMaterial* material = MSurf_TexInfo( surfID, model->brush.pShared )->material;
					if ( material != nullptr )
					{
						if ( material->NeedsPowerOfTwoFrameBufferTexture() )
						{
							return true;
						}
					}
				}
			}
			break;

			case mod_studio:
			{
				IMaterial *pMaterials[ 128 ];
				int materialCount = g_pStudioRender->GetMaterialListFromBodyAndSkin( model->studio, nSkin, nBody, std::size( pMaterials ), pMaterials );
				for ( int i = 0; i < materialCount; i++ )
				{
					if ( pMaterials[i] != nullptr )
					{
						// Bind material first so all material proxies execute
						CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
						pRenderContext->Bind( pMaterials[i], pClientRenderable );

						if ( pMaterials[i]->NeedsPowerOfTwoFrameBufferTexture() )
						{
							return true;
						}
					}
				}
			}
			break;
		}
	}

	return false;
}

RenderableTranslucencyType_t IVModelInfo::ComputeTranslucencyType( const model_t *model, int nSkin, int nBody )
{
	if ( model != nullptr )
		return Mod_ComputeTranslucencyType( (model_t *)model, nSkin, nBody );
	return RENDERABLE_IS_OPAQUE;
}

int	IVModelInfo::GetModelMaterialCount( const model_t *model ) const
{
	if (!model)
		return 0;
	return Mod_GetMaterialCount( (model_t *)model );
}

int IVModelInfo::GetModelMaterials( const model_t *model, int count, IMaterial** ppMaterials )
{
	if (!model)
		return 0;
	return Mod_GetModelMaterials( (model_t *)model, count, ppMaterials );
}

void IVModelInfo::GetIlluminationPoint( const model_t *model, IClientRenderable *pRenderable, const Vector& origin, 
	const QAngle& angles, Vector* pLightingOrigin )
{
	contract_assert( model->type == mod_studio );
	studiohdr_t* pStudioHdr = (studiohdr_t*)GetModelExtraData(model);
	if (pStudioHdr)
	{
		R_StudioGetLightingCenter( pRenderable, pStudioHdr, origin, angles, pLightingOrigin );
	}
	else
	{
		*pLightingOrigin = origin;
	}
}

int IVModelInfo::GetModelContents( int modelIndex ) const
{
	const model_t *pModel = GetModel( modelIndex );
	if ( pModel )
	{
		switch( pModel->type )
		{
		case mod_brush:
			return CM_InlineModelContents( modelIndex-1 );
		
		// BUGBUG: Studio contents?
		case mod_studio:
			return CONTENTS_SOLID;
		}
	}
	return 0;
}

extern double g_flAccumulatedModelLoadTimeVCollideSync;

vcollide_t *IVModelInfo::GetVCollide( const model_t *pModel ) const
{
	if ( !pModel )
		return nullptr;

	if ( pModel->type == mod_studio )
	{
		double t1 = Plat_FloatTime();
		vcollide_t *col = g_pMDLCache->GetVCollide( pModel->studio );
		double t2 = Plat_FloatTime();
		g_flAccumulatedModelLoadTimeVCollideSync += ( t2 - t1 );
		return col;
	}

	int i = GetModelIndex( GetModelName( pModel ) );
	if ( i >= 0 )
	{
		return GetVCollide( i );
	}

	return nullptr;
}

vcollide_t *IVModelInfo::GetVCollide( int modelIndex ) const
{
	// First model (index 0 )is is empty
	// Second model( index 1 ) is the world, then brushes/submodels, then players, etc.
	// So, we must subtract 1 from the model index to map modelindex to CM_ index
	// in cmodels, 0 is the world, then brushes, etc.
	if ( modelIndex < MAX_MODELS )
	{
		const model_t *pModel = GetModel( modelIndex );
		if ( pModel )
		{
			switch( pModel->type )
			{
			case mod_brush:
				return CM_GetVCollide( modelIndex-1 );
			case mod_studio:
				{
					double t1 = Plat_FloatTime();
					vcollide_t *col = g_pMDLCache->GetVCollide( pModel->studio );
					double t2 = Plat_FloatTime();
					g_flAccumulatedModelLoadTimeVCollideSync += ( t2 - t1 );
					return col;
				}
			}
		}
		else
		{
			// we may have the cmodels loaded and not know the model/mod->type yet
			return CM_GetVCollide( modelIndex-1 );
		}
	}
	return nullptr;
}

// Client must instantiate a KeyValues, which will be filled by this method
const char *IVModelInfo::GetModelKeyValueText( const model_t *model )
{
	if (!model || model->type != mod_studio)
		return nullptr;

	studiohdr_t* pStudioHdr = g_pMDLCache->GetStudioHdr( model->studio );
	if (!pStudioHdr)
		return nullptr;

	return pStudioHdr->KeyValueText();
}

static std::recursive_mutex g_ModelKeyValueMutex;
KeyValues *IVModelInfo::GetModelKeyValues( const model_t *pModel )
{
	// in case we enter this from multiple threads
	std::scoped_lock lock( g_ModelKeyValueMutex );
	if ( !pModel->m_pKeyValues )
	{
		const char *pKeyValueText = GetModelKeyValueText( pModel );
		KeyValues *pKV = new KeyValues("");
		if ( pKV->LoadFromBuffer( GetModelName( pModel ), pKeyValueText ) )
		{
			const_cast<model_t *>(pModel)->m_pKeyValues = pKV;
		}
		else
		{
			pKV->deleteThis();
		}
	}
	return pModel->m_pKeyValues;
}



bool IVModelInfo::GetModelKeyValue( const model_t *model, ks::text_writer &buf )
{
	if (!model || model->type != mod_studio)
		return false;

	studiohdr_t* pStudioHdr = g_pMDLCache->GetStudioHdr( model->studio );
	if (!pStudioHdr)
		return false;

	if ( pStudioHdr->numincludemodels == 0)
	{
		buf.put( pStudioHdr->KeyValueText() );
		return true;
	}

	virtualmodel_t *pVM = GetVirtualModel( pStudioHdr );

	if (pVM)
	{
		for (int i = 0; i < std::ssize( pVM->m_group ); i++)
		{
			const studiohdr_t* pSubStudioHdr = pVM->m_group[i].GetStudioHdr();
			if (pSubStudioHdr && pSubStudioHdr->KeyValueText())
			{
				buf.put( pSubStudioHdr->KeyValueText() );
			}
		}
	}
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *model - 
// Output : float
//-----------------------------------------------------------------------------
float IVModelInfo::GetModelRadius( const model_t *model )
{
	if ( !model )
		return 0.0f;
	return model->radius;
}


//-----------------------------------------------------------------------------
// Lovely studiohdrs
//-----------------------------------------------------------------------------
studiohdr_t *IVModelInfo::GetStudiomodel( const model_t *model )
{
	if ( model->type == mod_studio )
		return g_pMDLCache->GetStudioHdr( model->studio );

	return nullptr;
}

CPhysCollide *IVModelInfo::GetCollideForVirtualTerrain( int index )
{
	return CM_PhysCollideForDisp( index );
}

// Returns planes of non-nodraw brush model surfaces
int IVModelInfo::GetBrushModelPlaneCount( const model_t *model ) const
{
	if ( !model || model->type != mod_brush )
		return 0;

	return R_GetBrushModelPlaneCount( model );
}

void IVModelInfo::GetBrushModelPlane( const model_t *model, int nIndex, cplane_t &plane, Vector *pOrigin ) const
{
	if ( !model || model->type != mod_brush )
		return;

	plane = R_GetBrushModelPlane( model, nIndex, pOrigin );
}


int IVModelInfo::GetModelIndex( const char *name ) const
{
	if ( !name )
		return -1;

	// Order of preference: precached, networked, client-only.
	int nIndex = LookupPrecachedModelIndex( name );
	if ( nIndex != -1 )
		return nIndex;

	INetworkStringTable* pTable = GetDynamicModelStringTable();
	if ( pTable )
	{
		int netdyn = pTable->FindStringIndex( name );
		if ( netdyn != INVALID_STRING_INDEX )
		{
			contract_assert( !ks::is_valid_index( m_NetworkedDynamicModels, netdyn ) || V_strcmp( m_NetworkedDynamicModels[netdyn]->szPathName, name ) == 0 );
			return NETDYNAMIC_TO_MODEL( netdyn );
		}
	}

	return GetModelClientSideIndex( name );
}

int IVModelInfo::GetModelClientSideIndex( const char *name ) const
{
	if ( !m_ClientDynamicModelSlots.empty() )
	{
		FileNameHandle_t file = g_pFullFileSystem->FindFileName( name );
		if ( file )
		{
			if ( const int *pSlot = ks::find_ptr( m_ClientDynamicModelSlots, file ) )
			{
				contract_assert( V_strcmp( m_ClientDynamicModels[*pSlot]->szPathName, name ) == 0 );
				return CLIENTSIDE_TO_MODEL( *pSlot );
			}
		}
	}

	return -1;
}

int IVModelInfo::AddClientDynamicModel( model_t *pModel )
{
	auto [it, bInserted] = m_ClientDynamicModelSlots.try_emplace( pModel->fnHandle, 0 );
	if ( !bInserted )
	{
		contract_assert( m_ClientDynamicModels[it->second] == pModel );
		return it->second;
	}

	if ( m_ClientDynamicModelFreeSlots.empty() )
	{
		it->second = std::ssize( m_ClientDynamicModels );
		m_ClientDynamicModels.push_back( pModel );
	}
	else
	{
		it->second = m_ClientDynamicModelFreeSlots.back();
		m_ClientDynamicModelFreeSlots.pop_back();
		m_ClientDynamicModels[it->second] = pModel;
	}
	return it->second;
}

void IVModelInfo::RemoveClientDynamicModel( model_t *pModel )
{
	auto it = m_ClientDynamicModelSlots.find( pModel->fnHandle );
	if ( it == m_ClientDynamicModelSlots.end() || m_ClientDynamicModels[it->second] != pModel )
		return;

	m_ClientDynamicModels[it->second] = nullptr;
	m_ClientDynamicModelFreeSlots.push_back( it->second );
	m_ClientDynamicModelSlots.erase( it );
}

model_t *IVModelInfo::LookupDynamicModel( int i )
{
	contract_assert( IsDynamicModelIndex( i ) );
	if ( IsClientOnlyModelIndex( i ) )
	{
		int h = MODEL_TO_CLIENTSIDE( i );
		return ( h >= 0 && h < std::ssize( m_ClientDynamicModels ) ) ? m_ClientDynamicModels[ h ] : nullptr;
	}
	else
	{
		int netidx = MODEL_TO_NETDYNAMIC( i );
		if ( ks::is_valid_index( m_NetworkedDynamicModels, netidx ) && m_NetworkedDynamicModels[ netidx ] )
			return m_NetworkedDynamicModels[ netidx ];

		INetworkStringTable *pTable = GetDynamicModelStringTable();
		if ( pTable && (uint) netidx < (uint) pTable->GetNumStrings() )
		{
			GrowNetworkedDynamicModels( netidx );
			const char *name = pTable->GetString( netidx );
			model_t *pModel = modelloader->GetDynamicModel( name, false );
			m_NetworkedDynamicModels[ netidx ] = pModel;
			return pModel;
		}

		return nullptr;
	}
}


bool IVModelInfo::RegisterModelLoadCallback( int modelIndex, IModelLoadCallback* pCallback, bool bCallImmediatelyIfLoaded )
{
	const model_t *pModel = GetModel( modelIndex );
	contract_assert( pModel );
	if ( pModel && IsDynamicModelIndex( modelIndex ) )
	{
		return modelloader->RegisterModelLoadCallback( const_cast< model_t *>( pModel ), pCallback, bCallImmediatelyIfLoaded );
	}
	else if ( pModel && bCallImmediatelyIfLoaded )
	{
		pCallback->OnModelLoadComplete( pModel );
		return true;
	}
	return false;
}

void IVModelInfo::UnregisterModelLoadCallback( int modelIndex, IModelLoadCallback* pCallback )
{
	if ( modelIndex == -1 )
	{
		modelloader->UnregisterModelLoadCallback( nullptr, pCallback );
	}
	else if ( IsDynamicModelIndex( modelIndex ) )
	{
		const model_t *pModel = LookupDynamicModel( modelIndex );
		contract_assert( pModel );
		if ( pModel )
		{
			modelloader->UnregisterModelLoadCallback( const_cast< model_t *>( pModel ), pCallback );
		}
	}
}


bool IVModelInfo::IsDynamicModelLoading( int modelIndex )
{
	model_t *pModel = LookupDynamicModel( modelIndex );
	return pModel && modelloader->IsDynamicModelLoading( pModel );
}


void IVModelInfo::AddRefDynamicModel( int modelIndex )
{
	if ( IsDynamicModelIndex( modelIndex ) )
	{
		model_t *pModel = LookupDynamicModel( modelIndex );
		contract_assert( pModel );
		if ( pModel )
		{
			modelloader->AddRefDynamicModel( pModel, IsClientOnlyModelIndex( modelIndex ) );
		}
	}
}

void IVModelInfo::ReleaseDynamicModel( int modelIndex )
{
	if ( IsDynamicModelIndex( modelIndex ) )
	{
		model_t *pModel = LookupDynamicModel( modelIndex );
		contract_assert( pModel );
		if ( pModel )
		{
			modelloader->ReleaseDynamicModel( pModel, IsClientOnlyModelIndex( modelIndex ) );
		}
	}
}

void IVModelInfo::OnLevelChange()
{
	// Network string table has reset
	m_NetworkedDynamicModels.clear(); m_NetworkedDynamicModels.shrink_to_fit();

	// Force-unload any server-side models
	modelloader->ForceUnloadNonClientDynamicModels();
}

//-----------------------------------------------------------------------------
// Sets/gets a map-specified fade range
//-----------------------------------------------------------------------------
void IVModelInfo::SetScreenFadeRange( float flMinSize, float flMaxSize, ScreenFadeInfo_t *pFade )
{
	pFade->m_flMinScreenWidth = flMinSize;
	pFade->m_flMaxScreenWidth = flMaxSize;
	if ( pFade->m_flMaxScreenWidth <= pFade->m_flMinScreenWidth )
	{
		pFade->m_flMaxScreenWidth = pFade->m_flMinScreenWidth;
	}

	if (pFade->m_flMaxScreenWidth != pFade->m_flMinScreenWidth)
	{
		pFade->m_flFalloffFactor = 255.0f / (pFade->m_flMaxScreenWidth - pFade->m_flMinScreenWidth);
	}
	else
	{
		pFade->m_flFalloffFactor = 255.0f;
	}
}

void IVModelInfo::SetLevelScreenFadeRange( float flMinSize, float flMaxSize )
{
	if ( m_kind == kind_t::server )
		return;
	SetScreenFadeRange( flMinSize, flMaxSize, &m_LevelFade );
}

void IVModelInfo::GetLevelScreenFadeRange( float *pMinArea, float *pMaxArea ) const
{
	if ( m_kind == kind_t::server )
	{
		*pMinArea = 0;
		*pMaxArea = 0;
		return;
	}
	*pMinArea = m_LevelFade.m_flMinScreenWidth;
	*pMaxArea = m_LevelFade.m_flMaxScreenWidth;
}


//-----------------------------------------------------------------------------
// Sets/gets a map-specified per-view fade range
//-----------------------------------------------------------------------------
void IVModelInfo::SetViewScreenFadeRange( float flMinSize, float flMaxSize )
{
	if ( m_kind == kind_t::server )
		return;
	SetScreenFadeRange( flMinSize, flMaxSize, &m_ViewFade );
}


//-----------------------------------------------------------------------------
// Computes fade alpha based on distance fade + screen fade
//-----------------------------------------------------------------------------
unsigned char IVModelInfo::ComputeScreenFade( const Vector &vecAbsOrigin,
	float flRadius, float flFadeScale, const ScreenFadeInfo_t &fade )
{
	if ( ( fade.m_flMinScreenWidth <= 0 ) || (flFadeScale <= 0.0f) )
		return 255;

	CMatRenderContextPtr pRenderContext( materials );

	float flPixelWidth = pRenderContext->ComputePixelWidthOfSphere( vecAbsOrigin, flRadius ) / flFadeScale;

	unsigned char alpha = 0;
	if ( flPixelWidth > fade.m_flMinScreenWidth )
	{
		if ( (fade.m_flMaxScreenWidth >= 0) && (flPixelWidth < fade.m_flMaxScreenWidth) )
		{
			int nAlpha = fade.m_flFalloffFactor * (flPixelWidth - fade.m_flMinScreenWidth);
			alpha = clamp( nAlpha, 0, 255 );
		}
		else
		{
			alpha = 255;
		}
	}

	return alpha;
}

unsigned char IVModelInfo::ComputeLevelScreenFade( const Vector &vecAbsOrigin, float flRadius, float flFadeScale ) const
{
	if ( m_kind == kind_t::server )
		return 0;
	return ComputeScreenFade( vecAbsOrigin, flRadius, flFadeScale, m_LevelFade );
}

unsigned char IVModelInfo::ComputeViewScreenFade( const Vector &vecAbsOrigin, float flRadius, float flFadeScale ) const
{
	if ( m_kind == kind_t::server )
		return 0;
	return ComputeScreenFade( vecAbsOrigin, flRadius, flFadeScale, m_ViewFade );
}


//-----------------------------------------------------------------------------
// A method to get the material color + texture coordinate
//-----------------------------------------------------------------------------
IMaterial* BrushModel_GetLightingAndMaterial( const Vector &start, 
	const Vector &end, Vector &diffuseLightColor, Vector &baseColor)
{
	float textureS, textureT;
	IMaterial *material;

	// TEMP initialize these values until we can find why R_LightVec is not assigning values to them
	textureS = 0;
	textureT = 0;

	SurfaceHandle_t surfID = R_LightVec( start, end, true, diffuseLightColor, &textureS, &textureT );
	if( !IS_SURF_VALID( surfID ) || !MSurf_TexInfo( surfID ) )
	{
//		ConMsg( "didn't hit anything\n" );
		return 0;
	}
	else
	{
		material = MSurf_TexInfo( surfID )->material;
		material->GetLowResColorSample( textureS, textureT, baseColor.Base() );
//		ConMsg( "%s: diff: %f %f %f base: %f %f %f\n", material->GetName(), diffuseLightColor[0], diffuseLightColor[1], diffuseLightColor[2], baseColor[0], baseColor[1], baseColor[2] );
		return material;
	}
}

//-----------------------------------------------------------------------------
// Server / client specific parts, selected by m_kind
//-----------------------------------------------------------------------------
const model_t *IVModelInfo::GetModel( int modelindex ) const
{
	if ( IsDynamicModelIndex( modelindex ) )
		return const_cast< IVModelInfo * >( this )->LookupDynamicModel( modelindex );

	return m_kind == kind_t::server ? sv.GetModel( modelindex ) : GetBaseLocalClient().GetModel( modelindex );
}

int IVModelInfo::LookupPrecachedModelIndex( const char *name ) const
{
	return m_kind == kind_t::server ? sv.LookupModelIndex( name ) : GetBaseLocalClient().LookupModelIndex( name );
}

INetworkStringTable *IVModelInfo::GetDynamicModelStringTable() const
{
	return m_kind == kind_t::server ? sv.m_pDynamicModelTable : GetBaseLocalClient().m_pDynamicModelTable;
}

int IVModelInfo::RegisterDynamicModel( const char *name, bool bClientSide )
{
	if ( m_kind == kind_t::server )
	{
		// Server should not know about client-side dynamic models!
		contract_assert( !bClientSide );
		if ( bClientSide )
			return -1;

		char buf[256];
		V_strncpy( buf, name, std::size( buf ) );
		V_RemoveDotSlashes( buf, '/' );
		name = buf;

		contract_assert( StringHasPrefix( name, "models/" ) && V_strstr( name, ".mdl" ) != nullptr );

		// Already known? bClientSide should always be false and is asserted above.
		int index = GetModelIndex( name );
		if ( index != -1 )
			return index;

		INetworkStringTable *pTable = GetDynamicModelStringTable();
		contract_assert( pTable );
		if ( !pTable )
			return -1;

		// Register this model with the dynamic model string table
		contract_assert( pTable->FindStringIndex( name ) == INVALID_STRING_INDEX );
		bool bWasLocked = pTable->Lock( false );
		char nIsLoaded = 0;
		int netidx = pTable->AddString( true, name, 1, &nIsLoaded );	
		pTable->Lock( bWasLocked );

		// And also cache the model_t* pointer at this time
		GrowNetworkedDynamicModels( netidx );
		m_NetworkedDynamicModels[ netidx ] = modelloader->GetDynamicModel( name, bClientSide );

		contract_assert( MODEL_TO_NETDYNAMIC( ( short ) NETDYNAMIC_TO_MODEL( netidx ) ) == netidx );
		return NETDYNAMIC_TO_MODEL( netidx );
	}

	// Clients cannot register non-client-side dynamic models!
	contract_assert( bClientSide );
	if ( !bClientSide )
		return -1;

	char buf[256];
	V_strncpy( buf, name, std::size( buf ) );
	V_RemoveDotSlashes( buf, '/' );
	name = buf;

	contract_assert( V_strstr( name, ".mdl" ) != nullptr );

	// Already known? bClientSide should always be true and is asserted above.
	int index = GetModelClientSideIndex( name );
	if ( index != -1 )
		return index;

	// Lookup (or create) model_t* and register it to get a stable iterator index
	model_t* pModel = modelloader->GetDynamicModel( name, true );
	contract_assert( pModel );
	int localidx = AddClientDynamicModel( pModel );
	contract_assert( std::ssize( m_ClientDynamicModelSlots ) < ((32767 >> 1) - 2) );
	contract_assert( MODEL_TO_CLIENTSIDE( (short) CLIENTSIDE_TO_MODEL( localidx ) ) == localidx );
	return CLIENTSIDE_TO_MODEL( localidx );
}

int IVModelInfo::RegisterCombinedDynamicModel( const char *pszName, MDLHandle_t Handle )
{
	if ( m_kind == kind_t::server )
		return -1;

	int index = GetModelClientSideIndex( pszName );
	if ( index != -1 )
	{
		model_t *pModel = LookupDynamicModel( index );

//		pModel->studio = MDLHANDLE_INVALID;
		modelloader->UpdateDynamicCombinedModel( pModel, Handle, true );

		return index;
	}

	// Lookup (or create) model_t* and register it to get a stable iterator index
	model_t* pModel = modelloader->GetDynamicCombinedModel( pszName, true );
	pModel->studio = MDLHANDLE_INVALID;
	modelloader->UpdateDynamicCombinedModel( pModel, Handle, true );
	contract_assert( pModel );
	int localidx = AddClientDynamicModel( pModel );
	contract_assert( std::ssize( m_ClientDynamicModelSlots ) < ((32767 >> 1) - 2) );
	contract_assert( MODEL_TO_CLIENTSIDE( (short) CLIENTSIDE_TO_MODEL( localidx ) ) == localidx );
	return CLIENTSIDE_TO_MODEL( localidx );
}

void IVModelInfo::UpdateCombinedDynamicModel( int nModelIndex, MDLHandle_t Handle )
{
	if ( m_kind == kind_t::server )
		return;

	model_t *pModel = LookupDynamicModel( nModelIndex );
	if ( pModel )
	{
		modelloader->UpdateDynamicCombinedModel( pModel, Handle, true );
	}
}

int IVModelInfo::BeginCombinedModel( const char *pszName, bool bReuseExisting )
{
	if ( m_kind == kind_t::server )
		return -1;

	int iBaseModelIndex = GetModelClientSideIndex( pszName );

	if ( iBaseModelIndex == -1 && !bReuseExisting )
	{
		return -1;
	}

	MDLHandle_t	hHandle = g_pMDLCache->CreateCombinedModel( pszName );
	if ( hHandle == MDLHANDLE_INVALID )
	{
		return -1;
	}

	if ( iBaseModelIndex == -1 )
	{
		iBaseModelIndex = RegisterCombinedDynamicModel( pszName, hHandle );
	}
	else
	{
		model_t *pModel = LookupDynamicModel( iBaseModelIndex );
		modelloader->UpdateDynamicCombinedModel( pModel, hHandle, true );
	}

	return iBaseModelIndex;
}

bool IVModelInfo::SetCombineModels( int nModelIndex, const std::vector< SCombinerModelInput_t > &vecModelsToCombine )
{
	if ( m_kind == kind_t::server )
		return false;

	model_t *pModel = LookupDynamicModel( nModelIndex );

	return modelloader->SetCombineModels( pModel, vecModelsToCombine );
}

bool IVModelInfo::FinishCombinedModel( int nModelIndex, CombinedModelLoadedCallback pFunc, void *pUserData )
{
	if ( m_kind == kind_t::server )
		return false;

	model_t *pModel = LookupDynamicModel( nModelIndex );

	return modelloader->FinishCombinedModel( pModel, pFunc, pUserData );
}

void IVModelInfo::ReleaseCombinedModel( int nModelIndex )
{
	if ( m_kind == kind_t::server )
		return;

	model_t *pModel = LookupDynamicModel( nModelIndex );

	if ( pModel )
	{
		modelloader->ReleaseDynamicModel( pModel, true );
		RemoveClientDynamicModel( pModel );
	}
}

void IVModelInfo::GetModelMaterialColorAndLighting( const model_t *model, const Vector & origin,
	const QAngle & angles, trace_t* pTrace, Vector& lighting, Vector& matColor )
{
	if ( m_kind == kind_t::server )
	{
		Msg( "GetModelMaterialColorAndLighting:  Available on client only!\n" );
		return;
	}

	switch( model->type )
	{
	case mod_brush:
		{
			Vector origin_l, delta, delta_l;
			VectorSubtract( pTrace->endpos, pTrace->startpos, delta );

			// subtract origin offset
			VectorSubtract (pTrace->startpos, origin, origin_l);

			// rotate start and end into the models frame of reference
			if (angles[0] || angles[1] || angles[2])
			{
				Vector forward, right, up;
				AngleVectors (angles, &forward, &right, &up);

				// transform the direction into the local space of this entity
				delta_l[0] = DotProduct (delta, forward);
				delta_l[1] = -DotProduct (delta, right);
				delta_l[2] = DotProduct (delta, up);
			}
			else
			{
				VectorCopy( delta, delta_l );
			}

			Vector end_l;
			VectorMA( origin_l, 1.1f, delta_l, end_l );

			R_LightVecUseModel( ( model_t * )model );
			BrushModel_GetLightingAndMaterial( origin_l, end_l, lighting, matColor );
			R_LightVecUseModel();
			return;
		}

	case mod_studio:
		{
			// FIXME: Need some way of getting the material!
			matColor.Init( 0.5f, 0.5f, 0.5f );

			// Get the lighting at the point
			LightingState_t lightingState;
			LightcacheGetDynamic_Stats stats;
			LightcacheGetDynamic( pTrace->endpos, lightingState, stats, nullptr, LIGHTCACHEFLAGS_STATIC|LIGHTCACHEFLAGS_DYNAMIC|LIGHTCACHEFLAGS_LIGHTSTYLE|LIGHTCACHEFLAGS_ALLOWFAST );
			// Convert the light parameters into something studiorender can digest
			LightDesc_t desc[MAXLOCALLIGHTS];
			int count = 0;
			for (int i = 0; i < lightingState.numlights; ++i)
			{
				if (WorldLightToMaterialLight( lightingState.locallight[i], desc[count] ))
				{
					++count;
				}
			}

			// Ask studiorender to figure out the lighting
			g_pStudioRender->ComputeLighting( lightingState.r_boxcolor,
				count, desc, pTrace->endpos, pTrace->plane.normal, lighting );
			return;
		}
	}
}

void IVModelInfo::UpdateViewWeaponModelCache( const char **ppWeaponModels, int nWeaponModels )
{
	if ( m_kind == kind_t::client )
		modelloader->UpdateViewWeaponModelCache( ppWeaponModels, nWeaponModels );
}

void IVModelInfo::TouchWorldWeaponModelCache( const char **ppWeaponModels, int nWeaponModels )
{
	if ( m_kind == kind_t::client )
		modelloader->TouchWorldWeaponModelCache( ppWeaponModels, nWeaponModels );
}

void IVModelInfoClient::OnDynamicModelStringTableChanged( int nStringIndex, const char *pString, const void *pData )
{
	// Do a lookup to force an immediate insertion into our local lookup tables
	model_t* pModel = LookupDynamicModel( NETDYNAMIC_TO_MODEL( nStringIndex ) );

	// Notify model loader that the server-side state may have changed
	bool bServerLoaded = pData && ( *(char*)pData != 0 );
	modelloader->Client_OnServerModelStateChanged( pModel, bServerLoaded );
}

model_t *IVModelInfoClient::ReferenceModel( const char *name )
{
	return modelloader->ReferenceModel( name, IModelLoader::FMODELLOADER_REFERENCEMASK );
}

void IVModelInfoClient::UnreferenceModel( model_t *model )
{
	modelloader->UnreferenceModel( model, IModelLoader::FMODELLOADER_REFERENCEMASK );
}

void IVModelInfoClient::UnloadUnreferencedModels( void )
{
	modelloader->UnloadUnreferencedModels();
}


static IVModelInfo g_ModelInfoServer{ IVModelInfo::kind_t::server };
#include "engine_entry.h"
IVModelInfo &ks::eng::model_info_server() { return g_ModelInfoServer; }

// Expose IVModelInfo to the engine
IVModelInfo *modelinfo = &g_ModelInfoServer;

static IVModelInfoClient g_ModelInfoClient;
IVModelInfoClient &ks::eng::model_info_client() { return g_ModelInfoClient; }

// Expose IVModelInfo to the engine
IVModelInfoClient *modelinfoclient = &g_ModelInfoClient;
