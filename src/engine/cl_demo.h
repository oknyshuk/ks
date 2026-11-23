#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.basetypes;
import ks.core.types;
import ks.platform;
import ks.tier1.bitbuf;
import ks.tier1.keyvalues;
import ks.tier1.playerid;
#include "demofile.h"
#include "cl_demoactionmanager.h"
#include "netmessages_signon.h"
import std;
#include "cdll_int.h"
#include "string_t.h"

struct DemoCommandQueue
{
	DemoCommandQueue()
	{
		tick = 0;
	}
	int				tick;
	democmdinfo_t	info;
	int				filepos;
};

struct DemoCustomDataCallbackMapping_t
{
	pfnDemoCustomDataCallback pCallback;
	std::string name;
};

struct DemoHighlightEntry_t
{
	int nSeekToTick;
	int nFastForwardToTick;
	int nPlayToTick;
	int nActualFirstEventTick;
	int nActualLastEventTick;
	int nNumEvents;
	uint32 unAccountID;
};

class CHLTVServer;

class CDemoPlayer
{

public:
	// While set, the playback queries and controls below act on this HLTV server's demo playback
	void	SetHltvSource( CHLTVServer *pHltv ) { m_pHltvSource = pHltv; }
	bool	HasHltvSource() const { return m_pHltvSource != nullptr; }

public: // demo player interface:
	CDemoPlayer();
	~CDemoPlayer();

	bool	StartPlayback( const char *filename, bool bAsTimeDemo, CDemoPlaybackParameters_t const *pPlaybackParameters, int nStartingTick = -1 ) ;
	bool StartBroadcastPlayback( int nStartingTick );
	bool	IsPlayingBack( void ) const; // true if demo loaded and playing back
	bool	IsPlaybackPaused( void ) const; // true if playback paused
	bool	IsPlayingTimeDemo( void ) const; // true if playing back in timedemo mode
	CDemoPlaybackParameters_t const * GetDemoPlaybackParameters();
	void	PausePlayback( float seconds );
	void	SkipToTick( int tick, bool bRelative, bool bPause );
	void	SkipToImportantTick( const DemoImportantTick_t *pTick );

	void	ResumePlayback( void );
	void	StopPlayback( void );
	void	RestartPlayback( void );

	int		GetPlaybackStartTick( void );
	int		GetPlaybackTick( void );
	int 	GetPlaybackDeltaTick( void ) ;
	int		GetPacketTick( void ) ;
	float	GetPlaybackTimeScale( void );
	int		GetTotalTicks( void );

	bool	IsSkipping( void ) const; // true, if demo player skipping trough packets
	// true if demoplayer can skip backwards
	bool	CanSkipBackwards( void ) const { return m_pHltvSource != nullptr; }
	
	void	SetPlaybackTimeScale( float timescale );
	void	InterpolateViewpoint(); // override viewpoint
	netpacket_t *ReadPacket( void );
	void	ResetDemoInterpolation( void );

	void	SetPacketReadSuspended( bool bSuspendPacketReading );


	CDemoFile* GetDemoStream();
public:	// other public functions
	void	MarkFrame( float flFPSVariability );
	void	SetBenchframe( int tick, const char *filename );
	void	ResyncDemoClock( void );
	bool	CheckPausedPlayback( void );
	void	WriteTimeDemoResults( void );
	bool	ParseAheadForInterval( int curtick, int intervalticks );
	void	InterpolateDemoCommand( int nSlot, int targettick, DemoCommandQueue& prev, DemoCommandQueue& next );

	void	SetImportantEventData( const KeyValues *pData );
	void	GetImportantGameEventIDs();
	void	ScanForImportantTicks( void );
	int		FindNextImportantTick( int nCurrentTick, const char *pEventName = nullptr ); // -1 = no next important tick
	int		FindPreviousImportantTick( int nCurrentTick, const char *pEventName = nullptr ); // -1 = no previous important tick
	int		FindNextImportantTickByXuidAndEvent( int nCurrentTick, const CPlayerId &playerUID, const char *pKeyWithXuid, const char *pEventName = nullptr ); // -1 = no next important tick
	int		FindPreviousImportantTickByXuidAndEvent( int nCurrentTick, const CPlayerId &playerUID, const char *pKeyWithXuid, const char *pEventName = nullptr ); // -1 = no next important tick
	int		FindNextImportantTickByXuid( int nCurrentTick, const CPlayerId &playerUID ); // -1 = no next important tick

	const DemoImportantTick_t *GetImportantTick( int nIndex );
	const DemoImportantGameEvent_t *GetImportantGameEvent( const char *pszEventName );
	void	ListImportantTicks( void );
	void	SetHighlightXuid( uint64 xuid, bool bLowlights );
	void	ListHighlightData( void );

	bool	ScanDemo( const char *filename, const char* pszMode );

public:
	bool	OverrideView( democmdinfo_t& info );
	void	BuildHighlightList( void );

public:
	
	CDemoFile		m_DemoFile;
	int				m_nStartTick;	// For synchronizing playback during timedemo.
	int				m_nPreviousTick;
	netpacket_t		m_DemoPacket;	// last read demo packet
	bool			m_bPlayingBack; // true if demo playback
	bool			m_bPlaybackPaused; // true if demo is paused right now
	float			m_flAutoResumeTime; // how long do we pause demo playback
	float			m_flPlaybackRateModifier;
	int				m_nSkipToTick;	// skip to tick ASAP, -1 = off
	bool			m_bPacketReadSuspended;
	int				m_nTickToPauseOn;
	

	CDemoPlaybackParameters_t const *m_pPlaybackParameters;

	// view origin/angle interpolation:
	std::vector< DemoCommandQueue >	m_DestCmdInfo;
	democmdinfo_t					m_LastCmdInfo;
	bool							m_bInterpolateView;
	bool							m_bResetInterpolation;


	// timedemo stuff:
	bool			m_bTimeDemo;	// ture if in timedemo mode
	int				m_nTimeDemoStartFrame;	// host_tickcount at start
	double			m_flTimeDemoStartTime;	// Sys_FloatTime() at second frame of timedemo
	float			m_flTotalFPSVariability; // Frame rate variability
	int				m_nTimeDemoCurrentFrame; // last frame we read a packet
	int				m_nPacketTick;

	// benchframe stuff
	int				m_nSnapshotTick;
	char			m_SnapshotFilename[MAX_OSPATH];

	std::vector< DemoCustomDataCallbackMapping_t >	m_CustomDataCallbackMap; //maps callbacks in the file to callbacks in the dll when reading

	// important tick stuff
	std::vector< DemoImportantGameEvent_t >			m_ImportantGameEvents;
	std::vector< DemoImportantTick_t >				m_ImportantTicks;
	KeyValues										*m_pImportantEventData;

public:
	int				m_nRestartFilePos;
	bool			m_bSavedInterpolateState;
	CPlayerId		m_highlightPlayerID;
	int				m_nHighlightPlayerIndex;
	bool			m_bDoHighlightScan;
	std::vector< DemoHighlightEntry_t > m_highlights;
	int				m_nCurrentHighlight;
	bool			m_bLowlightsMode;
	bool			m_bScanMode;
	char			m_szScanMode[ 64 ];

private:
	CHLTVServer	*m_pHltvSource = nullptr;
};

class CDemoRecorder
{
public:
	~CDemoRecorder();
	CDemoRecorder();

	CDemoFile *GetDemoFile( void );
	int		GetRecordingTick( void );

	void	StartRecording( const char *filename, bool bContinuously );
	void	SetSignonState( SIGNONSTATE state );
	bool	IsRecording( void );
	void	PauseRecording( void );
	void	ResumeRecording( void );
	void	StopRecording( const CGameInfo *pGameInfo = nullptr );
	
	void	RecordCommand( const char *cmdstring );  // record a console command
	void	RecordUserInput( int cmdnumber );  // record a user input command
	void	RecordMessages( bf_read &data, int bits ); // add messages to current packet
	void	RecordPacket( void ); // packet finished, write all recorded stuff to file
	void	RecordServerClasses( ServerClass *pClasses ); // packet finished, write all recorded stuff to file
	void	RecordStringTables(); 
	void	RecordCustomData( int iCallbackIndex, const void *pData, std::size_t iDataLength ); //record a chunk of custom data

	void	ResetDemoInterpolation( void );

public:

	void	ResyncDemoClock( void );
	void	StartupDemoFile( void );
	void	StartupDemoHeader( void );
	void	CloseDemoFile( void );
	void	GetClientCmdInfo( democmdinfo_t& info );
	void	WriteDemoCvars( void );
	void	WriteBSPDecals( void );
	void	WriteSplitScreenPlayers( void );
	void	WriteMessages( bf_write &message );
	bool	ComputeNextIncrementalDemoFilename( char *name, int namesize );

public:
	CDemoFile		m_DemoFile;

	// For synchronizing playback during timedemo.
	int				m_nStartTick; // host_tickcount when starting recoring

	// Name of demo file we are appending onto.
	char			m_szDemoBaseName[ MAX_OSPATH ];  

	// For demo file handle
	bool			m_bIsDemoHeader;	// true, if m_hDemoFile is the header file
	bool			m_bCloseDemoFile;	// if true, demo file will be closed ASAP

	bool			m_bRecording;	  // true if recording
	bool			m_bContinuously; // start new record after each
	int				m_nDemoNumber;	// demo count, increases each changelevel
	int				m_nFrameCount;	// # of demo frames in this segment.

	bf_write		m_MessageData; // temp buffer for all network messages

	bool			m_bResetInterpolation;
};

extern CDemoPlayer *g_pClientDemoPlayer;
extern CDemoRecorder *g_pClientDemoRecorder;

struct RegisteredDemoCustomDataCallbackPair_t
{
	pfnDemoCustomDataCallback pCallback;
	string_t szSaveID;
};
extern std::vector< RegisteredDemoCustomDataCallbackPair_t > g_RegisteredDemoCustomDataCallbacks;
