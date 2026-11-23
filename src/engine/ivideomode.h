#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.basetypes;
import ks.platform;
import ks.tier1.byte_writer;
import ks.tier1.keyvalues;
import ks.tier1.kvpacker;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
#include "vmodes.h"
#include "modes.h"
import std;
#include "vtf/vtf.h"

struct MovieInfo_t;
class IVTFTexture;
class ITexture;


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class IVideoMode
{
public:	
	IVideoMode();
	IVideoMode( const IVideoMode& ) = delete;
	IVideoMode& operator=( const IVideoMode& ) = delete;

	bool			Init( );
	void			Shutdown( void );

	// Shows the start-up graphics based on the mod 
	// (Filesystem path for the mod must be set up first)
	void			DrawStartupGraphic();

	// Creates the game window, plays the startup movie, starts up the material system
	bool			CreateGameWindow( int nWidth, int nHeight, bool bWindowed, bool bNoWindowBorder );

	// Sets the game window in editor mode
	void			SetGameWindow( void *hWnd );

	// Sets the video mode, and re-sizes the window
	bool			SetMode( int nWidth, int nHeight, bool bWindowed, bool bNoWindowBorder );

	// Returns the fullscreen modes for the adapter the game was started on
	int				GetModeCount( void );
	struct vmode_s	*GetMode( int num );

	// Purpose: This is called in response to a WM_MOVE message
	// or whatever the equivalent that would be under linux
	void			UpdateWindowPosition( void );

	// Alt-tab handling
	void			RestoreVideo( void );
	void			ReleaseVideo( void );

	void			DrawNullBackground( void *hdc, int w, int h );
	void			InvalidateWindow();

	// Returns the video mode width + height. In the case of windowed mode,
	// it returns the width and height of the drawable region of the window.
	// (it doesn't include the window borders)
	int				GetModeWidth() const;
	int				GetModeHeight() const;
	bool			IsWindowedMode() const;
	bool			NoWindowBorder() const;

	// Returns the subrect to draw the client view into.
	// Coordinates are measured relative to the drawable region of the window
	const vrect_t &	GetClientViewRect( ) const;
	void			SetClientViewRect( const vrect_t &viewRect );

	// Lazily recomputes client view rect
	void			MarkClientViewRectDirty();

	void			TakeSnapshotTGA( const char *pFileName );
	void			TakeSnapshotTGARect( const char *pFilename, int x, int y, int w, int h, int resampleWidth, int resampleHeight, bool bPFM = false, CubeMapFaceIndex_t faceIndex = CUBEMAP_FACE_RIGHT );
	void			WriteMovieFrame( const MovieInfo_t& info );

	// Synchronizes cached mode width/height to actual SDL window size.
	// Call this after window creation, display changes, or when resolution may have changed.
	// Returns true if the values changed.
	bool			SyncToActualWindowSize();

	// Called when the window size changes (e.g., when moving between displays on Wayland).
	// Syncs all systems atomically and notifies panels.
	void			OnWindowSizeChanged( int nNewWidth, int nNewHeight );

	// Called back by the material system on mode change
	void			AdjustForModeChange();

private:
	bool			InitBase();
	void			ShutdownBase();
	void			RestoreVideoBase();
	void			ReleaseVideoBase();
	bool			GetInitialized() const;
	void			SetInitialized( bool init );
	void			AdjustWindow( int nWidth, int nHeight, int nBPP, bool bWindowed, bool bNoWindowBorder );
	void			ResetCurrentModeForNewResolution( int width, int height, bool bWindowed, bool bNoWindowBorder );
	int				GetModeBPP() const { return 32; }
	void			DrawStartupVideo();
	void			ComputeStartupGraphicName( char *pBuf, int nBufLen );

	// Finds the video mode in the list of video modes
	int				FindVideoMode( int nDesiredWidth, int nDesiredHeight, bool bWindowed );

	// Purpose: Returns the optimal refresh rate for the specified mode
	int				GetRefreshRateForMode( const vmode_t *pMode );

	vmode_t&		DefaultVideoMode() { return m_nCustomModeList[ - VIDEO_MODE_DEFAULT - 1 ]; }
	vmode_t&		RequestedWindowVideoMode() { return m_nCustomModeList[ - VIDEO_MODE_REQUESTED_WINDOW_SIZE - 1 ]; }

	// Purpose: Loads the startup graphic
	bool			SetupStartupGraphic();
	void			CenterEngineWindow( void *hWndCenter, int width, int height );
	void			BlitGraphicToHDC( void *hdc, byte *rgba, int imageWidth, int imageHeight, int x0, int y0, int x1, int y1 );
	void			BlitGraphicToHDCWithAlpha( void *hdc, byte *rgba, int imageWidth, int imageHeight, int x0, int y0, int x1, int y1 );
	IVTFTexture		*LoadVTF( const char *szFileName );
	void			RecomputeClientViewRect();
	void			ReleaseFullScreen();
	void			ReleaseFullScreenBase();
	void			ChangeDisplaySettingsToFullscreen( int nWidth, int nHeight, int nBPP, bool bDesktopFriendlyFullscreen );
	void			ChangeDisplaySettingsToFullscreenBase( int nWidth, int nHeight, int nBPP, bool bDesktopFriendlyFullscreen );
	void			ReadScreenPixels( int x, int y, int w, int h, void *pBuffer, ImageFormat format );
	void			ReadScreenPixelsBase( int x, int y, int w, int h, void *pBuffer, ImageFormat format );

	// PFM screenshot methods
	ITexture		*GetBuildCubemaps16BitTexture();
	ITexture		*GetFullFrameFB0();
	void			BlitHiLoScreenBuffersTo16Bit();
	void			TakeSnapshotPFMRect( const char *pFilename, int x, int y, int w, int h, int resampleWidth, int resampleHeight, CubeMapFaceIndex_t faceIndex );

	static constexpr int MAX_MODE_LIST = 512;
	static constexpr int VIDEO_MODE_DEFAULT = -1;
	static constexpr int VIDEO_MODE_REQUESTED_WINDOW_SIZE = -2;
	static constexpr int CUSTOM_VIDEO_MODES = 2;

	// Master mode list
	int				m_nNumModes;
	vmode_t			m_rgModeList[MAX_MODE_LIST];
	vmode_t			m_nCustomModeList[CUSTOM_VIDEO_MODES];
	bool			m_bInitialized;
	bool			m_bPlayedStartupVideo;

	// Renderable surface information
	int				m_nModeWidth;
	int				m_nModeHeight;
	int				m_nRenderWidth;
	int				m_nRenderHeight;
	bool			m_bWindowed;
	bool			m_bNoWindowBorder;
	bool			m_bSetModeOnce;

	// Client view rectangle
	vrect_t			m_ClientViewRect;
	bool			m_bClientViewRectDirty;

	// loading image
	IVTFTexture		*m_pBackgroundTexture;
	IVTFTexture		*m_pLoadingTexture;
	IVTFTexture		*m_pTitleTexture;
};


//-----------------------------------------------------------------------------
// Utilities for virtual screen coordinates
//-----------------------------------------------------------------------------
#define XRES(x)	( x  * ( ( float )videomode->GetModeWidth() / 640.0 ) )
#define YRES(y)	( y  * ( ( float )videomode->GetModeHeight() / 480.0 ) )


//-----------------------------------------------------------------------------
// Singleton accessor 
//-----------------------------------------------------------------------------
#if !defined( DEDICATED )
extern IVideoMode *videomode;
#endif


//-----------------------------------------------------------------------------
// Class factory 
//-----------------------------------------------------------------------------
void VideoMode_Create();
void VideoMode_Destroy();
