// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "IGameUIFuncs.h"
#include "igameevents.h"
module ks.client:game_controls.baseviewport;

import std;
import ks.platform;
import ks.tier1.keyvalues;
import ks.tier1.map_ops;
import :animating;


// viewport interface for the rest of the dll


//==============================================================================
// The VGUI viewport-panel system no longer has any panels (the HUD and menus are RocketUI
// documents), so the viewport only owns the animation controller and the per-slot singletons.
class CBaseViewport
{
public:
	enum class Kind
	{
		Normal,     // the per-splitscreen-slot viewport
		Fullscreen, // the fullscreen viewport
	};

	explicit CBaseViewport( Kind kind );
	~CBaseViewport() noexcept;

	void LevelInit( void ) {}

	void ShowPanel( const char *pName, bool state, KeyValues *data, bool autoDeleteData );
	void ShowPanel( const char *pName, bool state );

	void Start( IGameUIFuncs *pGameUIFuncs, IGameEventManager2 *pGameEventManager );

	void LoadHudLayout( void );

	CNoopAnimController *GetAnimationController() { return &m_AnimController; }

	int GetDeathMessageStartHeight( void );

protected:
	void SetAsFullscreenViewportInterface( void );
	bool IsFullscreenViewport() const;

protected:
	IGameUIFuncs*		m_GameuiFuncs; // for key binding details
	IGameEventManager2*	m_GameEventManager;

	bool				m_bInitialized;
	bool				m_bFullscreenViewport;

	CNoopAnimController	m_AnimController;

private:
	void InitViewportSingletons( void );
	Kind m_kind;
};

CBaseViewport *GetViewPortInterface();

CBaseViewport *GetFullscreenViewPortInterface();
