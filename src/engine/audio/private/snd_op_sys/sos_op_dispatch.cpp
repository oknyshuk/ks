// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// CSosOperator's dispatchers over the closed set of sound operators.

import std;
import ks.platform;

#include "sound.h"
#include "snd_channels.h"

#include "sos_op_kinds.h"

void CSosOperator::SetDefaults( void *pVoidMem ) const
{
	SosOperatorKinds::dispatch< ^^CSosOperator::SetDefaults_Impl >( this, m_Kind, pVoidMem );
}

std::size_t CSosOperator::GetSize() const
{
	return SosOperatorKinds::dispatch< ^^CSosOperator::GetSize_Impl >( this, m_Kind );
}

void CSosOperator::Execute( void *pVoidMem, channel_t *pChannel, CScratchPad *pScratchPad, CSosOperatorStack *pStack, int nOpIndex ) const
{
	SosOperatorKinds::dispatch< ^^CSosOperator::Execute_Impl >( this, m_Kind, pVoidMem, pChannel, pScratchPad, pStack, nOpIndex );
}

void CSosOperator::Print( void *pVoidMem, CSosOperatorStack *pStack, int nOpIndex, int nLevel ) const
{
	SosOperatorKinds::dispatch< ^^CSosOperator::Print_Impl >( this, m_Kind, pVoidMem, pStack, nOpIndex, nLevel );
}

void CSosOperator::OpHelp() const
{
	SosOperatorKinds::dispatch< ^^CSosOperator::OpHelp_Impl >( this, m_Kind );
}

void CSosOperator::ParseKV( CSosOperatorStack *pStack, void *pVoidMem, KeyValues *pParamKV ) const
{
	SosOperatorKinds::dispatch< ^^CSosOperator::ParseKV_Impl >( this, m_Kind, pStack, pVoidMem, pParamKV );
}

void CSosOperator::StackInit( void *pVoidMem, CSosOperatorStack *pStack, int nOpIndex )
{
	SosOperatorKinds::dispatch< ^^CSosOperator::StackInit_Impl >( this, m_Kind, pVoidMem, pStack, nOpIndex );
}

void CSosOperator::StackShutdown( void *pVoidMem, CSosOperatorStack *pStack, int nOpIndex )
{
	SosOperatorKinds::dispatch< ^^CSosOperator::StackShutdown_Impl >( this, m_Kind, pVoidMem, pStack, nOpIndex );
}
