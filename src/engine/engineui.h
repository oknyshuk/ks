#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
// Copyright (c) 2026 oknyshuk
import ks.platform;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;

// Purpose: Defines the interface that the GameUI dll exports

#include "iengineui.h"
#include "inputsystem/ButtonCode.h"

//-----------------------------------------------------------------------------
// Foward declarations
//-----------------------------------------------------------------------------
class IMatSystemSurface;
struct GameUIHooks;

GameUIHooks* GetGameUI( void );


//-----------------------------------------------------------------------------
// Global singleton interfaces related to VGUI 
//-----------------------------------------------------------------------------





// Purpose: singleton accessor
#ifndef DEDICATED
extern IEngineUI *EngineUI();
#endif
