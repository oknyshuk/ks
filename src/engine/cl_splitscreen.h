#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2008 Valve Corporation

import ks.core.basetypes;

class INetChannel;
class CClientState;
class ISplitScreen
{
public:
	ISplitScreen() = default;
	ISplitScreen( const ISplitScreen& ) = delete;
	ISplitScreen& operator=( const ISplitScreen& ) = delete;

	bool			Init();
	void			Shutdown();

	bool			AddSplitScreenUser( int nSlot, int nPlayerIndex );
	bool			AddBaseUser( int nSlot, int nPlayerIndex );
	bool			RemoveSplitScreenUser( int nSlot, int nPlayerIndex );
	int				GetActiveSplitScreenPlayerSlot();
	int				SetActiveSplitScreenPlayerSlot( int nSlot );

	bool			IsValidSplitScreenSlot( int nSlot );
	int				FirstValidSplitScreenSlot(); // -1 == invalid
	int				NextValidSplitScreenSlot( int nPreviousSlot ); // -1 == invalid

	int				GetNumSplitScreenPlayers();
	int				GetSplitScreenPlayerEntity( int nSlot );
	INetChannel		*GetSplitScreenPlayerNetChan( int nSlot );

	bool			IsDisconnecting( int nSlot );
	void			SetDisconnecting( int nSlot, bool bState );

	bool			SetLocalPlayerIsResolvable( char const *pchContext, int nLine, bool bResolvable );
	bool			IsLocalPlayerResolvable();

	CClientState			&GetLocalPlayer( int nSlot = -1 );

	struct SplitSlot_t
	{
		short			m_nActiveSplitScreenPlayer = 0;
		// Can a call to C_BasePlayer::GetLocalPlayer be resolved in client .dll (inside a setactivesplitscreenuser scope?)
		unsigned short	m_bLocalPlayerResolvable : 1 = false;
		unsigned short	m_bMainThread : 1 = false;
		unsigned short	pad : 14;
	};

private:
	int FindSplitPlayerSlot( int nPlayerEntityIndex );

	// Each thread (mainly an issue in the client .dll) can have it's own "active" context.  The per thread data is allocated as needed
	SplitSlot_t *GetSplitSlot();

	struct SplitPlayer_t;	// defined in cl_splitscreen.cpp (holds a CClientState)
	SplitPlayer_t *m_SplitScreenPlayers[ MAX_SPLITSCREEN_CLIENTS ];
	int			m_nActiveSplitScreenUserCount;
	bool		m_bInitialized = false;
};

#ifndef DEDICATED
extern ISplitScreen *splitscreen;
#endif

class CSetActiveSplitScreenPlayerGuard
{
public:
	CSetActiveSplitScreenPlayerGuard( char const *pchContext, int nLine, int slot );
	~CSetActiveSplitScreenPlayerGuard();
private:
	char const *m_pchContext;
	int m_nLine;
	int	 m_nSaveSlot;
	bool m_bResolvable;
};

inline constexpr auto IS_LOCAL_PLAYER_RESOLVABLE = true;
template <typename T1, typename T2, typename T3> [[gnu::always_inline]] inline constexpr auto SET_LOCAL_PLAYER_RESOLVABLE( T1 a, T2 b, T3 c ) { return true; }
#define SET_ACTIVE_SPLIT_SCREEN_PLAYER_SLOT( x )

#define ACTIVE_SPLITSCREEN_PLAYER_GUARD( slot )

#define FOR_EACH_VALID_SPLITSCREEN_PLAYER( iteratorName ) for ( int iteratorName = 0; iteratorName == 0; ++iteratorName )

#define ASSERT_LOCAL_PLAYER_RESOLVABLE()
#define GET_ACTIVE_SPLITSCREEN_SLOT() ( 0 )
[[gnu::always_inline]] inline constexpr auto GET_NUM_SPLIT_SCREEN_PLAYERS() { return 1; }
template <typename T1> [[gnu::always_inline]] inline constexpr auto IS_VALID_SPLIT_SCREEN_SLOT( T1 i ) { return ( ( i ) == 0 ); }
