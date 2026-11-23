// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) Valve Corporation

import std;


import ks.core.color;
import ks.core.logging;
import ks.platform;
import ks.tier1.keyvalues;
import ks.tier1.strtools;

#include "sound.h"
#include "soundservice.h"
#include "filesystem.h"

#include "snd_channels.h"
#include "snd_audio_source.h"
#include "snd_dev_xaudio.h"

#include "audio/private/posix_stubs.h"

#include "sos_op.h"
#include "sos_op_dashboard.h"
#include "sos_op_kinds.h"

#include "snd_dma.h"

extern Color OpColor;
extern Color ConnectColor;
extern Color ResultColor;


//-----------------------------------------------------------------------------
// CSosOperatorDashboard
//-----------------------------------------------------------------------------
SOS_BEGIN_OPERATOR_CONSTRUCTOR( CSosOperatorDashboard, "get_dashboard" )
SOS_REGISTER_OUTPUT_FLOAT( CSosOperatorDashboard, m_flOutput, SO_SINGLE, "output" )
SOS_END_OPERATOR_CONSTRUCTOR( CSosOperatorDashboard, "get_dashboard" )

void CSosOperatorDashboard::SetDefaults_Impl( void *pVoidMem ) const
{
	CSosOperatorDashboard_t *pStructMem = (CSosOperatorDashboard_t *)pVoidMem;

	SOS_INIT_OUTPUT_VAR( m_flOutput, SO_SINGLE, 1.0 )
		pStructMem->m_bMusic = true;

}

void CSosOperatorDashboard::Execute_Impl( void *pVoidMem, channel_t *pChannel, CScratchPad *pScratchPad, CSosOperatorStack *pStack, int nOpIndex ) const
{
	CSosOperatorDashboard_t *pStructMem = (CSosOperatorDashboard_t *)pVoidMem;

	float flValue = 1.0;
	if ( pStructMem->m_bMusic )
	{
		flValue = S_GetDashboarMusicMixValue();
	}
	pStructMem->m_flOutput[0] = flValue;

}
void CSosOperatorDashboard::Print_Impl( void *pVoidMem, CSosOperatorStack *pStack, int nOpIndex, int nLevel ) const
{
	//	CSosOperatorDashboard_t *pStructMem = (CSosOperatorDashboard_t *)pVoidMem;
	PrintBaseParams( pVoidMem, pStack, nOpIndex, nLevel );
	///	Log_Msg( LOG_SND_OPERATORS, OpColor, "%*sDashboard: %s\n", nLevel, "    ", pStructMem->m_nConvar );
}
void CSosOperatorDashboard::OpHelp_Impl( ) const
{
}

void CSosOperatorDashboard::ParseKV_Impl( CSosOperatorStack *pStack, void *pVoidMem, KeyValues *pOpKeys ) const
{
	CSosOperatorDashboard_t *pStructMem = (CSosOperatorDashboard_t *)pVoidMem;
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
				else if ( !V_strcasecmp( pParamString, "ds_type" ) )
				{
					if ( !V_strcasecmp( pValueString, "music" ) )
					{
						pStructMem->m_bMusic = true;
					}
					else
					{
						pStructMem->m_bMusic = false;
					}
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
