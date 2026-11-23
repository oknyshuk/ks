#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include "baseserver.h"
#include "baseclient.h"
#include "hltvdemo.h"
#include "baseclientstate.h"
#include "clientframe.h"
#include "networkstringtable.h"
#include <ihltv.h>
import std;
import ks.core.basetypes;
import ks.core.platform;
import ks.core.tslist;
import ks.core.types;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.bitbuf;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.keyvalues;
import ks.tier1.netadr;
import ks.tier1.ns_address;
import ks.tier1.playerid;

inline constexpr auto HLTV_BUFFER_VOICE = 0; // player voice data
inline constexpr auto HLTV_BUFFER_SOUNDS = 1; // unreliable sounds
inline constexpr auto HLTV_BUFFER_TEMPENTS = 2; // temporary/event entities
inline constexpr auto HLTV_BUFFER_RELIABLE = 3; // reliable messages
inline constexpr auto HLTV_BUFFER_UNRELIABLE = 4; // unreliable messages
inline constexpr auto HLTV_BUFFER_MAX = 5; // end marker

// proxy dispatch modes
#define DISPATCH_MODE_OFF			0
#define DISPATCH_MODE_AUTO			1
#define DISPATCH_MODE_ALWAYS		2

extern ConVar tv_debug;

class CHLTVFrame : public CClientFrame
{
public:
	CHLTVFrame();
	~CHLTVFrame();

	void	Reset(); // resets all data & buffers
	void	FreeBuffers();
	void	AllocBuffers();
	bool	HasData();
	void	CopyHLTVData( const CHLTVFrame &frame );

	uint GetMemSize()const;
public:

	// message buffers:
	bf_write	m_Messages[HLTV_BUFFER_MAX];
};

struct CFrameCacheEntry_s
{
	CClientFrame* pFrame;
	int	nTick;
};

class CDeltaEntityCache
{
	struct DeltaEntityEntry_s
	{
		DeltaEntityEntry_s *pNext;
		int	nDeltaTick;
		int nBits;
	};

public:
	CDeltaEntityCache();
	~CDeltaEntityCache();

	void SetTick( int nTick, int nMaxEntities );
	unsigned char* FindDeltaBits( int nEntityIndex, int nDeltaTick, int &nBits );
	void AddDeltaBits( int nEntityIndex, int nDeltaTick, int nBits, bf_write *pBuffer );
	void Flush();

protected:
	int	m_nTick;	// current tick
	int	m_nMaxEntities;	// max entities = length of cache
	int m_nCacheSize;
	DeltaEntityEntry_s* m_Cache[MAX_EDICTS]; // array of pointers to delta entries
};


class CBaseClient;
class CBaseServer;
class IHLTVDirector;

class CHLTVServer : public CBaseServer, public CClientFrameManager, public IHLTVServer
{
	friend class CClientState;

	typedef CBaseServer BaseClass;

public:
	CHLTVServer( uint nInstance, float flSnapshotRate );
	~CHLTVServer();

public: // CBaseServer interface:
	void	Init (bool bIsDedicated);
	void	Shutdown( void );
	void	Clear( void );
	bool	IsHLTV( void ) const { return true; };
	bool	IsMultiplayer( void ) const { return true; };
	void	FillServerInfo(ks::net::CSVCMsg_ServerInfo &serverinfo);
	void	GetNetStats( float &avgIn, float &avgOut );
	int		GetChallengeType ( const ns_address &adr );
	const char *GetName( void ) const;
	const char *GetPassword() const;
	const char *GetHltvRelayPassword() const;
	CBaseClient *ConnectClient ( const ns_address &adr, int protocol, int challenge, int authProtocol, 
		const char *name, const char *password, const char *hashedCDkey, int cdKeyLen,
		const SplitPlayerConnects_t &splitScreenClients, bool isClientLowViolence, CrossPlayPlatform_t clientPlatform );

	bool GetRedirectAddressForConnectClient( const ns_address &adr, const SplitPlayerConnects_t &splitScreenClients, ns_address *pNetAdrRedirect );

	bool	CheckHltvPasswordMatch( const char *szPasswordProvidedByClient, const char *szServerRequiredPassword, CPlayerId playeridClient );

	bool	GetClassBaseline( ServerClass *pClass, SerializedEntityHandle_t *pHandle);

public:
	void	FireGameEvent(IGameEvent *event);

public: // IHLTVServer interface:
	void	GetExternalStats( int &numExternalTotalViewers, int &numExternalLinkedViewers );
	void	GetRelayStats( int &proxies, int &slots, int &clients );

	bool	IsTVRelay();			// true if we're running a relay (i.e. this is the opposite of IsMasterProxy()).



	//similar to the standard stop recording, but this allows for specifying a tick before which frames can be dropped. This is very useful for
	//shutdown to prevent memory spikes
	void	StopRecordingAndFreeFrames( bool bFreeClientFrames, const CGameInfo *pGameInfo = nullptr );



public: // demo playback through the client demo player (CDemoPlayer::SetHltvSource)
	CDemoFile *GetDemoFile();
	int		GetPlaybackStartTick( void );
	int		GetPlaybackTick( void );
	bool	StartPlayback( const char *filename, bool bAsTimeDemo, CDemoPlaybackParameters_t const *pPlaybackParameters, int );
	bool	IsPlayingBack( void )const;
	bool	IsPlaybackPaused( void )const;
	void	SetPlaybackTimeScale( float timescale );
	float	GetPlaybackTimeScale( void );

public:
	void	StartMaster(CBaseClient *client); // start HLTV server as master proxy
	void	ConnectRelay(const char *address); // connect to other HLTV proxy
	void	StartDemo(const char *filename); // starts playing back a demo file
	void    StartRelay( void ); // start HLTV server as relay proxy
	bool	SendNetMsg( INetMessage &msg, bool bForceReliable = false, bool bVoice = false );
	bool	NETMsg_PlayerAvatarData( const ks::net::CNETMsg_PlayerAvatarData& msg );
	void	RunFrame();
	void	SetMaxClients( int number );
	void	Changelevel( bool bInactivateClients );

	void	UserInfoChanged( int nClientIndex );
	void	SendClientMessages ( bool bSendSnapshots );
	bool	SendClientMessages( CBaseClient *pClient );
	CClientFrame *AddNewFrame( CClientFrame * pFrame ); // add new frame, returns HLTV's copy
	void	SignonComplete( void );
	void	LinkInstanceBaselines( void );
	void	BroadcastEventLocal( IGameEvent *event, bool bReliable ); // broadcast event but not to relay proxies
	void	BroadcastLocalChat( const char *pszChat, const char *pszGroup ); // broadcast event but not to relay proxies
	void	BroadcastLocalTitle( CBaseClient *client = nullptr ); // NULL = broadcast to all
	bool	DispatchToRelay( CBaseClient *pClient);
	bf_write *GetBuffer( int nBuffer);
	CClientFrame *GetDeltaFrame( int nTick );
	CClientFrame *ExpandAndGetClientFrame( int nTick, bool bExact );

	inline  CBaseClient* Client( int i ) { return m_Clients[i]; }

	//called to add a new frame to HLTV by the server, which will be encoded as a delta frame instead of a raw frame, which will then be held in transit and expanded once
	//it is time to be replayed to clients (helps to save a huge amount of memory for long delays)
	void	AddNewDeltaFrame( CClientFrame *pClientFrame );

	void UpdateHltvExternalViewers( uint32 numTotalViewers, uint32 numLinkedViewers );

	void DumpMem();

	uint GetInstanceIndex()const { return m_nInstanceIndex; }
	float GetSnapshotRate()const { return m_flSnapshotRate; }
	void FixupConvars( CNETMsg_SetConVar_t &convars );
public:

public:
	CBaseClient *CreateNewClient( int slot );
	void		UpdateTick( void );
	void		UpdateStats( void );
	void		InstallStringTables( void );
	void		UninstallStringTables( void );
	void		RestoreTick( int tick );
	void		EntityPVSCheck( CClientFrame *pFrame );
	void		InitClientRecvTables();
	void		FreeClientRecvTables();
	void		ReadCompleteDemoFile();
	void		ResyncDemoClock();


	//when frames come in, we delta compress them to strip out all of the state that hasn't changed. This is necessary since otherwise the HLTV will have to hold ALL state for all frames
	//that are buffered, which is far too costly
	struct SHLTVDeltaEntity_t
	{
		//a constant used to denote that no packed data is associated with this object
		static const SerializedEntityHandle_t	knNoPackedData = (SerializedEntityHandle_t)-1;

		SHLTVDeltaEntity_t();
		~SHLTVDeltaEntity_t();

		//the original index that we came from
		uint16						m_nSourceIndex;
		//how many proxy recipients should be associated with this entity (note this can be non-zero but have a NULL pointer indicating no value changes)
		uint16						m_nNumRecipients;
		//the serial number of this entity (this might be able to be 16 bits which would be nice)
		int32						m_nSerialNumber;	
		// This is the tick this PackedEntity was created on (-1 means reuse the previous one)
		int32						m_nSnapshotCreationTick;
		//the class that this entity maps to
		ServerClass					*m_pServerClass;	
		//pointer to the new recipient values if different
		CSendProxyRecipients		*m_pNewRecipients;
		//the delta encoded properties that have changed since the last tick. Note that this can be NULL or NoPackedData to represent that certain parts of the reconstructed class are missing
		SerializedEntityHandle_t	m_SerializedEntity;
		//the next entity in our list
		SHLTVDeltaEntity_t			*m_pNext;
	};

	struct SHLTVDeltaFrame_t
	{
		SHLTVDeltaFrame_t();
		~SHLTVDeltaFrame_t();

		//a bit list that contains all of the entities that should just be copied forward
		uint32				*m_pCopyEntities;

		//the client frame which contains a custom snap shot that has been allocated
		CHLTVFrame			*m_pClientFrame;

		//the entities that we have delta compressed, these will be expanded into the snapshot when needed (we only store entries for valid ones)
		SHLTVDeltaEntity_t	*m_pEntities;
		uint32				m_nNumValidEntities;
		//the total number of entities that were in the list so we can expand and have the necessary gaps
		uint32				m_nTotalEntities;

		//our previous snapshot that we delta compressed from, used to expand out the properties when needed
		CFrameSnapshot		*m_pRelativeFrame;

		//This points to the original snapshot it was generated from. This is intended only for development testing/validation
		CFrameSnapshot		*m_pSourceFrame;

		//the next frame in our list (newest is at the tail of the list)
		SHLTVDeltaFrame_t	*m_pNewerDeltaFrame;

		std::size_t GetMemSize()const;
	};

	//the newest delta frame that we've encoded
	SHLTVDeltaFrame_t		*m_pOldestDeltaFrame;
	SHLTVDeltaFrame_t		*m_pNewestDeltaFrame;

	//the last frame that we took a snapshot from (so we can delta encode subsequent ones)
	CFrameSnapshot			*m_pLastSourceSnapshot;
	CFrameSnapshot			*m_pLastTargetSnapshot;

	//given a source snapshot, this will create a copy of it for the delta encoding, so it has all data except the entities
	CFrameSnapshot*		CloneDeltaSnapshot( const CFrameSnapshot *pCopySnapshot );

	//given a current frame being encoded, and a previous frame that was last encoded, this will handle creating a packed list of the entities and adding this list to
	//the provided HLTV delta frame
	void				CreateDeltaFrameEntities( SHLTVDeltaFrame_t* pOutputEntities, const CFrameSnapshot *pCurrFrame, const CFrameSnapshot *pPrevFrame );

	//given a delta frame, this will expand the snapshot to be a full absolute snapshot
	void				ExpandDeltaFrameToFullFrame( SHLTVDeltaFrame_t *pDeltaFrame );

	//called to handle converting all queued delta frames to full frames up to the specified tick (inclusive). This will handle removing them from
	//the delta queue and adding them to the client frame list
	void				ExpandDeltaFramesToTick( int nTick );

	//called to free all delta frames that are queued
	void				FreeAllDeltaFrames( );

	CDemoFile *GetDemoStream() { return &m_DemoFile; }
public:

	CClientState m_ClientState;
	CHLTVDemoRecorder m_DemoRecorder;			// HLTV demo object for recording and playback
	CBaseServer		*m_Server;		// pointer to source server (sv.)
	int				m_nFirstTick;	// first known server tick;
	int				m_nLastTick;	// last tick from AddFrame()
	CHLTVFrame		*m_CurrentFrame; // current delayed HLTV frame
	int				m_nViewEntity;	// the current entity HLTV is tracking
	CHLTVFrame		m_HLTVFrame;	// all incoming messages go here until Snapshot is made

	bool			m_bSignonState;	// true if connecting to server
	float			m_flFPS;		// FPS the proxy is running;
	int				m_nGameServerMaxClients; // max clients on game server
	float			m_fNextSendUpdateTime;	// time to send next HLTV status messages 
	RecvTable		*m_pRecvTables[kMaxDatatables];
	int				m_nRecvTables;
	Vector			m_vPVSOrigin; 
	bool			m_bMasterOnlyMode;

	netadr_t		m_RootServer;		// HLTV root server
	int				m_nGlobalSlots;
	int				m_nGlobalClients;
	int				m_nGlobalProxies;
	int				m_nExternalTotalViewers;
	int				m_nExternalLinkedViewers;

	char			m_DemoEventsBuffer[NET_MAX_DATAGRAM_PAYLOAD];
	bf_write		m_DemoEventWriteBuffer;

	INetworkStringTableContainer m_NetworkStringTables;

	CDeltaEntityCache				m_DeltaCache;
	std::vector< CFrameCacheEntry_s >	m_FrameCache;
	std::recursive_mutex				m_FrameCacheMutex; // locks frame cache

	typedef std::map< uint32, std::unique_ptr< CNETMsg_PlayerAvatarData_t > > PlayerAvatarDataMap_t;
	PlayerAvatarDataMap_t m_mapPlayerAvatarData;

	// demoplayer stuff:
	CDemoFile		m_DemoFile;		// for demo playback
	int				m_nStartTick;
	democmdinfo_t	m_LastCmdInfo;
	bool			m_bPlayingBack;
	bool			m_bPlaybackPaused; // true if demo is paused right now
	float			m_flPlaybackRateModifier;
	int				m_nSkipToTick;	// skip to tick ASAP, -1 = off
	const uint		m_nInstanceIndex;
	float			m_flSnapshotRate;
};

enum { HLTV_SERVER_MAX_COUNT = 2 };
extern CHLTVServer *g_pHltvServer[ HLTV_SERVER_MAX_COUNT ];	// The global HLTV server/object. NULL on xbox.
extern bool IsHltvActive();

// given the con-command arguments, selects one or more hltv servers and enumerates them, iterator (of a vector of HLTV servers) style
class CActiveHltvServerSelector
{
protected:
	int m_nIndex, m_nMask;
public:
	CActiveHltvServerSelector( const CCommand &args );

	operator CHLTVServer* ( )
	{
		return m_nIndex < HLTV_SERVER_MAX_COUNT ? g_pHltvServer[ m_nIndex ] : nullptr;
	}
	CHLTVServer *operator->()
	{
		return m_nIndex < HLTV_SERVER_MAX_COUNT ? g_pHltvServer[ m_nIndex ] : nullptr;
	}
	bool Next()
	{
		if ( m_nIndex >= HLTV_SERVER_MAX_COUNT )
			return false;
		while ( ++m_nIndex < HLTV_SERVER_MAX_COUNT )
		{
			CHLTVServer *hltv = g_pHltvServer[ m_nIndex ];
			if ( ( ( 1 << m_nIndex ) & m_nMask ) && hltv && hltv->IsActive() )
				return true;
		}
		return false; // no more active HLTV instances
	}
	uint GetIndex()const { return m_nIndex; }
protected:
};

template <bool bActiveOnly >
class THltvServerIterator
{
protected:
	int m_nIndex;
public:
	THltvServerIterator( ) { m_nIndex = -1; Next(); }

	operator CHLTVServer* ( )
	{
		return m_nIndex < HLTV_SERVER_MAX_COUNT ? g_pHltvServer[ m_nIndex ] : nullptr;
	}
	CHLTVServer *operator->( )
	{
		return m_nIndex < HLTV_SERVER_MAX_COUNT ? g_pHltvServer[ m_nIndex ] : nullptr;
	}
	bool Next()
	{
		if ( m_nIndex >= HLTV_SERVER_MAX_COUNT )
			return false;
		while ( ++m_nIndex < HLTV_SERVER_MAX_COUNT )
		{
			CHLTVServer *hltv = g_pHltvServer[ m_nIndex ];
			if ( hltv )
			{
				if ( bActiveOnly )
				{
					if ( hltv->IsActive() )
						return true;
				}
				else
				{
					return true;
				}
			}
		}
		return false; // no more active HLTV instances
	}
	uint GetIndex()const { return m_nIndex; }
protected:
};

typedef THltvServerIterator<true> CActiveHltvServerIterator;
typedef THltvServerIterator<false> CHltvServerIterator;
