// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: Implements the Effects API
// Created:  YWB 9/5/2000

#include "quakedef.h"
#include "r_efx.h"
#include "r_efxextern.h"
#include "r_local.h"
#include "cl_main.h"
#include "decal.h"
#include "client.h"
import ks.core.basetypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.transform;
import ks.math.vector;
import ks.tier1.createinterface;

// Effects API object.
static IVEfx efx;

// Engine internal accessor to effects api ( see cl_parsetent.cpp, etc. )
IVEfx *g_pEfx = &efx;
 
extern	CClientState	cl;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int IVEfx::Draw_DecalIndexFromName( char *name )
{
	bool found = false;
	return ::Draw_DecalIndexFromName( name, &found );
}

//-----------------------------------------------------------------------------
// Retrieve decal texture name from decal by index
//-----------------------------------------------------------------------------
const char *IVEfx::Draw_DecalNameFromIndex( int nIndex )
{
	return ::Draw_DecalNameFromIndex( nIndex );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : textureIndex - 
//			entity - 
//			modelIndex - 
//			position - 
//			flags - 
//-----------------------------------------------------------------------------
void IVEfx::DecalShoot( int textureIndex, int entity, const model_t *model, const Vector& model_origin, const QAngle& model_angles, const Vector& position, const Vector *saxis, int flags, const Vector *pNormal, int nAdditionalDecalFlags )
{
	color32 white = {255,255,255,255};
	DecalColorShoot( textureIndex, entity, model, model_origin, model_angles, position, saxis, flags, white, pNormal, nAdditionalDecalFlags );
}

void IVEfx::DecalColorShoot( int textureIndex, int entity, const model_t *model, const Vector& model_origin, const QAngle& model_angles, 
	const Vector& position, const Vector *saxis, int flags, const color32 &rgbaColor, const Vector *pNormal, int nAdditionalDecalFlags )
{
	Vector localPosition = position;
	if ( entity ) 	// Not world?
	{
		matrix3x4_t matrix;
		AngleMatrix( model_angles, model_origin, matrix );
		VectorITransform( position, matrix, localPosition );
	}

	::R_DecalShoot( textureIndex, entity, model, localPosition, saxis, flags, rgbaColor, pNormal, nAdditionalDecalFlags );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *material - 
//			userdata - 
//			entity - 
//			*model - 
//			position - 
//			*saxis - 
//			flags - 
//			&rgbaColor - 
//-----------------------------------------------------------------------------
void IVEfx::PlayerDecalShoot( IMaterial *material, void *userdata, int entity, const model_t *model, const Vector& model_origin, const QAngle& model_angles, 
	const Vector& position, const Vector *saxis, int flags, const color32 &rgbaColor, int nAdditionalDecalFlags )
{
	Vector localPosition = position;
	if ( entity ) 	// Not world?
	{
		matrix3x4_t matrix;
		AngleMatrix( model_angles, model_origin, matrix );
		VectorITransform( position, matrix, localPosition );
	}

	R_PlayerDecalShoot( material, userdata, entity, model, position, saxis, flags, rgbaColor, nAdditionalDecalFlags );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : key - 
// Output : dlight_t
//-----------------------------------------------------------------------------
dlight_t *IVEfx::CL_AllocDlight( int key )
{
	return ::CL_AllocDlight( key );
}

int IVEfx::CL_GetActiveDLights( dlight_t *pList[MAX_DLIGHTS] )
{
	int nOut = 0;
	if ( g_bActiveDlights )
	{
		for ( int i=0; i < MAX_DLIGHTS; i++ )
		{
			if ( r_dlightactive & (1 << i) )
			{
				pList[nOut++] = &cl_dlights[i];
			}
		}
	}
	return nOut;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : key - 
// Output : dlight_t
//-----------------------------------------------------------------------------
dlight_t *IVEfx::CL_AllocElight( int key )
{
	return ::CL_AllocElight( key );
}


// Given an elight key, find it. Does not search ordinary dlights. May return NULL.
dlight_t *IVEfx::GetElightByKey( int key )
{
	if ( g_bActiveElights )
	{
		for ( unsigned int i = 0 ; i < MAX_ELIGHTS ; ++i )
		{
			// if the keys match...
			if (cl_elights[i].key == key)
			{
				// then if the light is active, return it. If it's died,
				// return NULL.
				if ( cl_elights[i].die > GetBaseLocalClient().GetTime() ) 
				{
					return cl_elights + i;
				}
				else
				{
					return nullptr;
				}
			}
		}
	}

	// if we are down here, we found nothing, or no lights were active
	return nullptr;
}

// Expose it to the client .dll
static IVEfx s_Singleton_CVEfx;
#include "engine_entry.h"
IVEfx &ks::eng::efx() { return s_Singleton_CVEfx; }
