#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.basetypes;
import ks.math.compressed_vector;
import ks.math.lightdesc;
import ks.math.mathlib;
import ks.math.vector;
import ks.math.vector4d;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.iappsystem;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.strtools;
import ks.tier1.text_writer;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.vstdlib.callqueue;
import ks.vstdlib.jobthread;
#include "istudiorender.h"
#include "tier3/tier3.h"
#include "studio.h"
import std;
#include "studiorender.h"

//-----------------------------------------------------------------------------
// Foward declarations
//-----------------------------------------------------------------------------
class CStudioRender;


//-----------------------------------------------------------------------------
// Global interfaces
//-----------------------------------------------------------------------------
extern CStudioRender *g_pStudioRenderImp;


struct FlexWeights_t
{
	float *m_pFlexWeights;
	float *m_pFlexDelayedWeights;
};



//-----------------------------------------------------------------------------
// Helper to queue up calls if necessary
//-----------------------------------------------------------------------------
#define QUEUE_STUDIORENDER_CALL( FuncName, ClassName, pObject, ... )	\
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );			\
	ICallQueue *pCallQueue = pRenderContext->GetCallQueue();			\
	if ( !pCallQueue || studio_queue_mode.GetInt() == 0 )				\
	{																	\
		pObject->FuncName( __VA_ARGS__ );								\
	}																	\
	else																\
	{																	\
		pCallQueue->QueueCall( pObject, &ClassName::FuncName, ##__VA_ARGS__ );	\
	}

#define QUEUE_STUDIORENDER_CALL_RC( FuncName, ClassName, pObject, pRenderContext, ... )	\
	ICallQueue *pCallQueue = pRenderContext->GetCallQueue();			\
	if ( !pCallQueue || studio_queue_mode.GetInt() == 0 )				\
	{																	\
		pObject->FuncName( __VA_ARGS__ );								\
	}																	\
	else																\
	{																	\
		pCallQueue->QueueCall( pObject, &ClassName::FuncName, ##__VA_ARGS__ );	\
	}
