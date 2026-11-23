// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 2005 Valve Corporation
// Copyright (c) 2026 oknyshuk

export module ks.tier1.interfaces;

import std;
import ks.platform;

export extern "C++" {

//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
class ICvar;
class ILocalize;

class IColorCorrectionSystem;
class IDebugTextureInfo;
class IFileSystem;
class IInputSystem;
class IInputStackSystem;
class IMaterialSystem;
class IMaterialSystemHardwareConfig;
class IP4;
class IResourceAccessControl;
class IPrecacheSystem;
class IResourceSystem;
class IVBAllocTracker;
class IMatchFramework;
class IStudioRender;
class IDataCache;
class IMDLCache;
class IPhysicsCollision;
class ISoundEmitterSystemBase;
class IRocketUI;

//-----------------------------------------------------------------------------
// Global system pointers. Each one is defined next to the object it points at
// (or in interfaces.cpp when no implementation is linked) and is set by static
// initialization, so it is valid before main() runs.
//-----------------------------------------------------------------------------
extern ICvar *cvar;
extern ICvar *g_pCVar;
extern ILocalize *g_pLocalize;
extern IFileSystem *g_pFullFileSystem;
extern IResourceSystem *g_pResourceSystem;
extern IMaterialSystem *materials;
extern IMaterialSystem *g_pMaterialSystem;
extern IInputSystem *g_pInputSystem;
extern IInputStackSystem *g_pInputStackSystem;
extern IMaterialSystemHardwareConfig *g_pMaterialSystemHardwareConfig;
extern IDebugTextureInfo *g_pMaterialSystemDebugTextureInfo;
extern IVBAllocTracker *g_VBAllocTracker;
extern IColorCorrectionSystem *colorcorrection;
extern IP4 *p4;
extern IResourceAccessControl *g_pResourceAccessControl;
extern IPrecacheSystem *g_pPrecacheSystem;
extern IMatchFramework *g_pMatchFramework;
extern IRocketUI *g_pRocketUI;
extern IStudioRender *g_pStudioRender;
extern IStudioRender *studiorender;
extern IDataCache *g_pDataCache;
extern IMDLCache *g_pMDLCache;
extern IMDLCache *mdlcache;
extern IPhysicsCollision *g_pPhysicsCollision;
extern ISoundEmitterSystemBase *g_pSoundEmitterSystem;

}
