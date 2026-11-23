// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) Valve Corporation

import std;



import ks.core.basetypes;
import ks.core.color;
import ks.core.logging;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.keyvalues;
#include "sound.h"
#include "soundservice.h"
#include "filesystem.h"

#include "snd_channels.h"
#include "snd_audio_source.h"
#include "snd_dev_xaudio.h"

#include "audio/private/posix_stubs.h"
#include "client.h"

#include "sos_op.h"
#include "sos_op_player_info.h"
#include "sos_op_kinds.h"

extern Color OpColor;
extern Color ConnectColor;
extern Color ResultColor;


// ConVar snd_sos_show_source_info("snd_sos_show_source_info", "0" );

//-----------------------------------------------------------------------------
// CSosOperatorViewInfo
//-----------------------------------------------------------------------------

SOS_BEGIN_OPERATOR_CONSTRUCTOR( CSosOperatorViewInfo, "game_view_info" )

SOS_REGISTER_OUTPUT_FLOAT( CSosOperatorViewInfo, m_flOutPosition, SO_VEC3, "output_position" );
SOS_REGISTER_OUTPUT_FLOAT( CSosOperatorViewInfo, m_flOutPosition_x, SO_SINGLE, "output_position_x" );
SOS_REGISTER_OUTPUT_FLOAT( CSosOperatorViewInfo, m_flOutPosition_y, SO_SINGLE, "output_position_y" );
SOS_REGISTER_OUTPUT_FLOAT( CSosOperatorViewInfo, m_flOutPosition_z, SO_SINGLE, "output_position_z" );

SOS_REGISTER_OUTPUT_FLOAT( CSosOperatorViewInfo, m_flOutAngles, SO_VEC3, "output_angles" );

SOS_REGISTER_OUTPUT_FLOAT( CSosOperatorViewInfo, m_flOutVelocityVector, SO_VEC3, "output_velocity_vector" );
SOS_REGISTER_OUTPUT_FLOAT( CSosOperatorViewInfo, m_flOutVelocityVector_x, SO_SINGLE, "output_velocity_vector_x" );
SOS_REGISTER_OUTPUT_FLOAT( CSosOperatorViewInfo, m_flOutVelocityVector_y, SO_SINGLE, "output_velocity_vector_y" );
SOS_REGISTER_OUTPUT_FLOAT( CSosOperatorViewInfo, m_flOutVelocityVector_z, SO_SINGLE, "output_velocity_vector_z" );

SOS_REGISTER_OUTPUT_FLOAT( CSosOperatorViewInfo, m_flOutVelocity, SO_FLOAT, "output_velocity" );
SOS_REGISTER_OUTPUT_FLOAT( CSosOperatorViewInfo, m_flOutVelocityXY, SO_FLOAT, "output_velocity_xy" );

// SOS_REGISTER_OUTPUT_FLOAT( CSosOperatorViewInfo, m_flOutSourceCount, SO_SINGLE, "output_source_count" );
SOS_REGISTER_INPUT_FLOAT( CSosOperatorViewInfo, m_flInputSourceIndex, SO_SINGLE, "input_source_index" );

SOS_END_OPERATOR_CONSTRUCTOR( CSosOperatorViewInfo, "game_view_info"  )


void CSosOperatorViewInfo::SetDefaults_Impl( void *pVoidMem ) const
{
	CSosOperatorViewInfo_t *pStructMem = (CSosOperatorViewInfo_t *)pVoidMem;

	SOS_INIT_OUTPUT_VAR( m_flOutPosition, SO_VEC3, 0.0 )
	SOS_INIT_OUTPUT_VAR( m_flOutPosition_x, SO_SINGLE, 0.0 )
	SOS_INIT_OUTPUT_VAR( m_flOutPosition_y, SO_SINGLE, 0.0 )
	SOS_INIT_OUTPUT_VAR( m_flOutPosition_z, SO_SINGLE, 0.0 )

	SOS_INIT_OUTPUT_VAR( m_flOutVelocityVector, SO_VEC3, 0.0 )
	SOS_INIT_OUTPUT_VAR( m_flOutVelocityVector_x, SO_SINGLE, 0.0 )
	SOS_INIT_OUTPUT_VAR( m_flOutVelocityVector_y, SO_SINGLE, 0.0 )
	SOS_INIT_OUTPUT_VAR( m_flOutVelocityVector_z, SO_SINGLE, 0.0 )

	SOS_INIT_OUTPUT_VAR( m_flOutVelocity, SO_SINGLE, 0.0 )
	SOS_INIT_OUTPUT_VAR( m_flOutVelocityXY, SO_SINGLE, 0.0 )

	SOS_INIT_OUTPUT_VAR( m_flOutAngles, SO_VEC3, 0.0 )

	// not yet fully supporting splitscreen in operators
//	SOS_INIT_OUTPUT_VAR( m_flOutSourceCount, SO_SINGLE, 1.0 )
	SOS_INIT_INPUT_VAR( m_flInputSourceIndex, SO_SINGLE, 0.0 )

	pStructMem->m_vecPrevPosition.Init();
	pStructMem->m_flPrevTime = g_pSoundServices->GetHostTime();
}

void CSosOperatorViewInfo::Execute_Impl( void *pVoidMem, channel_t *pChannel, CScratchPad *pScratchPad, CSosOperatorStack *pStack, int nOpIndex ) const
{
#ifndef DEDICATED
	CSosOperatorViewInfo_t *pStructMem = (CSosOperatorViewInfo_t *)pVoidMem;
	
	// for future use with splitscreen
	int nCurIndex = (int) pStructMem->m_flInputSourceIndex[0];
	if( nCurIndex > MAX_SPLITSCREEN_CLIENTS -1 )
	{
		Log_Warning( LOG_SND_OPERATORS, "Error: %s, input_source_index %i is greater than MAX_SPLITSCREEN_CLIENTS, clamped\n", pStack->GetOperatorName( nOpIndex ), nCurIndex );
		nCurIndex = MAX_SPLITSCREEN_CLIENTS -1;
	}
	else if ( nCurIndex < 0 )
	{
		Log_Warning( LOG_SND_OPERATORS, "Error: %s, input_source_index %i is invalid, clamped\n", pStack->GetOperatorName( nOpIndex ), nCurIndex );
		nCurIndex = 0;
	}

	// first frame init position to avoid, erroneous deltas, zero is best option
	if(	pStructMem->m_flPrevTime == 0.0 )
	{
		VectorCopy( ( pScratchPad->m_vPlayerOrigin[ nCurIndex ]), pStructMem->m_vecPrevPosition );	
	}

	// calculate delta time for this operator updates
	float flCurTime = g_ClientGlobalVariables.curtime;
	float flDeltaTime = flCurTime - pStructMem->m_flPrevTime;
	pStructMem->m_flPrevTime = flCurTime;

	if( flDeltaTime > 0.0 )
	{

		// per/sec factor	
		float flPerSec = 1.0 / flDeltaTime;	

		pStructMem->m_flOutPosition[0] = ( pScratchPad->m_vPlayerOrigin[ nCurIndex ] )[0];
		pStructMem->m_flOutPosition[1] = ( pScratchPad->m_vPlayerOrigin[ nCurIndex ] )[1];
		pStructMem->m_flOutPosition[2] = ( pScratchPad->m_vPlayerOrigin[ nCurIndex ] )[2];

		// this is temporary for accessing single elements in array, will be a [] "feature" later when there's time
		pStructMem->m_flOutPosition_x[0] = 	pStructMem->m_flOutPosition[0];
		pStructMem->m_flOutPosition_y[0] = 	pStructMem->m_flOutPosition[1];
		pStructMem->m_flOutPosition_z[0] = 	pStructMem->m_flOutPosition[2];

		// get raw velocity vector
		Vector vPositionDelta;
		vPositionDelta[0] = pStructMem->m_flOutPosition[0] - pStructMem->m_vecPrevPosition[0];
		vPositionDelta[1] = pStructMem->m_flOutPosition[1] - pStructMem->m_vecPrevPosition[1];
		vPositionDelta[2] = pStructMem->m_flOutPosition[2] - pStructMem->m_vecPrevPosition[2];

		// scale vector to per/sec
		Vector vVelocity = vPositionDelta * flPerSec;
		pStructMem->m_flOutVelocityVector[0] = vVelocity[0];
		pStructMem->m_flOutVelocityVector[1] = vVelocity[1];
		pStructMem->m_flOutVelocityVector[2] = vVelocity[2];

		// this is temporary for accessing single elements in array, will be a "feature" later when there's time
		pStructMem->m_flOutVelocityVector_x[0] = pStructMem->m_flOutVelocityVector[0];
		pStructMem->m_flOutVelocityVector_y[0] = pStructMem->m_flOutVelocityVector[1];
		pStructMem->m_flOutVelocityVector_z[0] = pStructMem->m_flOutVelocityVector[2];
		
		pStructMem->m_flOutVelocity[0] = vVelocity.Length();

		pStructMem->m_flOutVelocityXY[0] = vVelocity.Length2D();

		VectorCopy( ( pScratchPad->m_vPlayerOrigin[ nCurIndex ] ), pStructMem->m_vecPrevPosition );	

	}


#endif
}



void CSosOperatorViewInfo::Print_Impl( void *pVoidMem, CSosOperatorStack *pStack, int nOpIndex, int nLevel ) const
{
//	CSosOperatorViewInfo_t *pStructMem = (CSosOperatorViewInfo_t *)pVoidMem;
	PrintBaseParams( pVoidMem, pStack, nOpIndex, nLevel );
}

void CSosOperatorViewInfo::OpHelp_Impl( ) const
{
}

void CSosOperatorViewInfo::ParseKV_Impl( CSosOperatorStack *pStack, void *pVoidMem, KeyValues *pOpKeys ) const
{
	CSosOperatorViewInfo_t *pStructMem = (CSosOperatorViewInfo_t *)pVoidMem;

	KeyValues *pParams = pOpKeys->GetFirstSubKey();
	while ( pParams )
	{
		const char *pParamString = pParams->GetName();
		const char *pValueString = pParams->GetString();
		if ( pParamString && *pParamString )
		{
			if ( pValueString && *pValueString )
			{
				if ( BaseParseKV( pStack, (CSosOperator_t *)pStructMem, pParamString, pValueString ) )
				{

				}
				else
				{
					Log_Warning( LOG_SND_OPERATORS, "Error: Operator %s, unknown sound operator attribute %s\n",  pStack->m_pCurrentOperatorName, pParamString );
				}
			}
		}
		pParams = pParams->GetNextKey();
	}
}
