#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
// Copyright (c) 2026 oknyshuk

import std;
import ks.platform;
import ks.tier1.interfaces;

// In-game panels are cropped to the current engine viewport size
enum PaintMode_t
{
	PAINT_UIPANELS		= (1<<0),
	PAINT_INGAMEPANELS  = (1<<1),
};

class CSysModule;
class IMaterial;
class KeyValues;
struct InputEvent_t;
struct InputContextHandle_t__;
using InputContextHandle_t = InputContextHandle_t__ *;

// enumeration of level loading progress bar spots
enum LevelLoadingProgress_e
{
	PROGRESS_INVALID = -2,
	PROGRESS_DEFAULT = -1,

	PROGRESS_NONE,
	PROGRESS_CHANGELEVEL,
	PROGRESS_SPAWNSERVER,
	PROGRESS_LOADWORLDMODEL,
	PROGRESS_CRCMAP,
	PROGRESS_CRCCLIENTDLL,
	PROGRESS_CREATENETWORKSTRINGTABLES,
	PROGRESS_PRECACHEWORLD,
	PROGRESS_CLEARWORLD,
	PROGRESS_LEVELINIT,
	PROGRESS_PRECACHE,
	PROGRESS_ACTIVATESERVER,
	PROGRESS_BEGINCONNECT,
	PROGRESS_SIGNONCHALLENGE,
	PROGRESS_SIGNONCONNECT,
	PROGRESS_SIGNONCONNECTED,
	PROGRESS_PROCESSSERVERINFO,
	PROGRESS_PROCESSSTRINGTABLE,
	PROGRESS_SIGNONNEW,
	PROGRESS_SENDCLIENTINFO,
	PROGRESS_SENDSIGNONDATA,
	PROGRESS_SIGNONSPAWN,
	PROGRESS_CREATEENTITIES,
	PROGRESS_FULLYCONNECTED,
	PROGRESS_PRECACHELIGHTING,
	PROGRESS_READYTOPLAY,
	PROGRESS_HIGHESTITEM,	// must be last item in list
};


//-----------------------------------------------------------------------------
// Purpose: Centerpoint for handling all user interface in the engine
//-----------------------------------------------------------------------------
class IEngineUI
{
public:
	IEngineUI();
	~IEngineUI();
	IEngineUI( const IEngineUI& ) = delete;
	IEngineUI& operator=( const IEngineUI& ) = delete;

	void Init();
	void Connect();
	void Shutdown();
	bool SetVGUIDirectories();
	bool IsInitialized() const;
	bool Key_Event( const InputEvent_t &event );
	void UpdateButtonState( const InputEvent_t &event );
	void PostInit();

	// handlers for game UI (main menu)
	void ActivateGameUI();
	bool HideGameUI();
	bool IsGameUIVisible();

	// console
	void ShowConsole();
	void HideConsole();
	bool IsConsoleVisible();
	void ClearConsole();

	void HideDebugSystem();

	// level loading
	void OnLevelLoadingStarted( const char *levelName, bool bLocalServer );
	void OnLevelLoadingFinished();
	void NotifyOfServerConnect(const char *game, int IP, int connectionPort);
	void NotifyOfServerDisconnect();
	void EnabledProgressBarForNextLoad() { m_bShowProgressDialog = true; }
	void UpdateProgressBar(LevelLoadingProgress_e progress, bool showDialog = true );
	void UpdateProgressBar( float progress, const char *pszDesc = nullptr, bool showDialog = true );
	void SetProgressBias( float bias );
	void UpdateCustomProgressBar( float progress, const wchar_t *desc );
	void StartCustomProgress();
	void FinishCustomProgress();
	void UpdateSecondaryProgressBarWithFile( float progress, const char *pDesc, int nBytesTotal );
	void UpdateSecondaryProgressBar( float progress, const wchar_t *desc );
	void ShowErrorMessage();
	void HideLoadingPlaque();
	void StartLoadingScreenForCommand( const char* command );
	void StartLoadingScreenForKeyValues( KeyValues* keyValues );

	// Should pause?
	bool ShouldPause();
	void SetGameDLLPanelsVisible( bool show ) {}
	// Allows the level loading progress to show map-specific info
	void SetProgressLevelName( const char *levelName );

	void Simulate();

	void SetNotAllowedToHideGameUI( bool bNotAllowedToHide ) { m_bNotAllowedToHideGameUI = bNotAllowedToHide; }
	void SetNotAllowedToShowGameUI( bool bNotAllowedToShow ) { m_bNotAllowedToShowGameUI = bNotAllowedToShow; }

	void NeedConnectionProblemWaitScreen();
	void ShowPasswordUI( char const *pchCurrentPW );
	void OnToolModeChanged( bool bGameMode );

	InputContextHandle_t GetGameUIInputContext() { return m_hGameUIInputContext; }

	bool IsPlayingFullScreenVideo();

private:
	void SetEngineVisible( bool state );

	bool IsShiftKeyDown();
	bool IsAltKeyDown();
	bool IsCtrlKeyDown();

	static constexpr int MAX_NUM_FACTORIES = 5;
	CreateInterfaceFn m_FactoryList[MAX_NUM_FACTORIES];
	int m_iNumFactories;


	bool m_bGameUIVisible;

	// progress bar
	bool m_bShowProgressDialog;
	LevelLoadingProgress_e m_eLastProgressPoint;

	// progress bar debugging
	int m_nLastProgressPointRepeatCount;
	double m_flLoadingStartTime;
	struct LoadingProgressEntry_t
	{
		double flTime;
		LevelLoadingProgress_e eProgress;
	};
	std::vector< LoadingProgressEntry_t > m_LoadingProgress;

	bool					m_bSaveProgress : 1;
	// game ui hiding control
	bool					m_bNotAllowedToHideGameUI : 1;
	bool					m_bNotAllowedToShowGameUI : 1;

	// used to start the progress from an arbitrary position
	float					m_ProgressBias;

	InputContextHandle_t m_hGameUIInputContext;

	IMaterial *m_pConstantColorMaterial;
};


