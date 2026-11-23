// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include <netmessages.h>
#include "baseclientstate.h"
#include "hltvserver.h"
#include "quakedef.h"
#include "cl_main.h"
#include "host.h"
#include "dt_recv_eng.h"
#include "dt_common_eng.h"
#include "framesnapshot.h"
#include "clientframe.h"
#include "ents_shared.h"
#include "server.h"
#include "eiface.h"
#include "server_class.h"
#include "cdll_engine_int.h"
#include "sv_main.h"
#include "changeframelist.h"
#include "GameEventManager.h"
#include "dt_recv_decoder.h"
import std;
#include "cl_demo.h"
import ks.core.basetypes;
import ks.core.dbg;
import ks.tier1.bitbuf;
import ks.tier1.checksum_crc;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.netadr;
import ks.tier1.strtools;

static void HLTV_Callback_InstanceBaseline( void *object, INetworkStringTable *stringTable, int stringNumber, char const *newString, void const *newData )
{
	// relink server classes to instance baselines
	CHLTVServer *pHLTV = (CHLTVServer*)object;
	pHLTV->m_ClientState.UpdateInstanceBaseline( stringNumber );
	pHLTV->LinkInstanceBaselines();
}

extern std::vector< std::unique_ptr< CRecvDecoder > > g_RecvDecoders;

extern	ConVar tv_autorecord;
static	ConVar tv_autoretry( "tv_autoretry", "1", FCVAR_RELEASE, "Relay proxies retry connection after network timeout" );
static	ConVar tv_timeout( "tv_timeout", "30", FCVAR_RELEASE, "GOTV connection timeout in seconds." );
		ConVar tv_snapshotrate("tv_snapshotrate", "32", FCVAR_RELEASE | FCVAR_REPLICATED, "Snapshots broadcasted per second" ); // for the best quality of replay, use 64
		ConVar tv_snapshotrate1( "tv_snapshotrate1", "32", FCVAR_RELEASE, "Snapshots broadcasted per second, GOTV[1]" ); // set this to 128 to record 128-tick server demo

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////



void CClientState::hltv_Init( CHLTVServer *pHltvServer )
{
	m_pHLTV = pHltvServer;
	m_pNewClientFrame = nullptr;
	m_pCurrentClientFrame = nullptr;
	m_bSaveMemory = false;

	eventid_hltv_status = -1;
	eventid_hltv_title = -1;
}


void CClientState::CopyNewEntity( 
	CEntityReadInfo &u,
	int iClass,
	int iSerialNum
	)
{
	ServerClass *pServerClass = SV_FindServerClass( iClass );
	contract_assert( pServerClass );
	
	ClientClass *pClientClass = GetClientClass( iClass );
	contract_assert( pClientClass );

	const int ent = u.m_nNewEntity;

	// copy class & serial
	CFrameSnapshot *pSnapshot = u.m_pTo->GetSnapshot();
	pSnapshot->m_pEntities[ent].m_nSerialNumber = iSerialNum;
	pSnapshot->m_pEntities[ent].m_pClass = pServerClass;

	// Get either the static or instance baseline.
	int nFromTick = 0;	// MOTODO get tick when baseline last changed

	SerializedEntityHandle_t oldbaseline = SERIALIZED_ENTITY_HANDLE_INVALID;

	PackedEntity *baseline = u.m_bAsDelta ? GetEntityBaseline( u.m_nBaseline, ent ) : nullptr;

	if ( baseline && baseline->m_pClientClass == pClientClass )
	{
		oldbaseline = baseline->GetPackedData();
	}
	else
	{
		// Every entity must have a static or an instance baseline when we get here.
		if ( !( GetClassBaseline( iClass, &oldbaseline ) ) ) Error("HLTV_CopyNewEntity: GetDynamicBaseline(%d) failed.", iClass);
	}

	// create new ChangeFrameList containing all properties set as changed
	int nFlatProps = SendTable_GetNumFlatProps( pServerClass->m_pTable );
	CChangeFrameList *pChangeFrame = nullptr;
	
	if ( !m_bSaveMemory )
	{
		pChangeFrame = new CChangeFrameList( nFlatProps, nFromTick );
	}

	// Now make a PackedEntity and store the new packed data in there.
	PackedEntity *pPackedEntity = framesnapshotmanager->CreatePackedEntity( pSnapshot, ent );
	pPackedEntity->SetChangeFrameList( pChangeFrame );
	pPackedEntity->SetServerAndClientClass( pServerClass, pClientClass );

	// Make space for the baseline data.
	SerializedEntityHandle_t newbaseline = g_pSerializedEntities->AllocateSerializedEntity(__FILE__, __LINE__);

	std::vector< int > changedProps;

	RecvTable_ReadFieldList( pClientClass->m_pRecvTable, *u.m_pBuf, u.m_DecodeEntity, -1, false );

	// decode basline, is compressed against zero values 
	RecvTable_MergeDeltas( pClientClass->m_pRecvTable, oldbaseline, u.m_DecodeEntity, newbaseline, -1, &changedProps );

	// update change tick in ChangeFrameList
	if ( pChangeFrame )
	{
		pChangeFrame->SetChangeTick( changedProps.data(), std::ssize( changedProps ), pSnapshot->m_nTickCount );
	}

	if ( u.m_bUpdateBaselines )
	{
		SetEntityBaseline( (u.m_nBaseline==0)?1:0, pClientClass, u.m_nNewEntity, newbaseline );
	}

	pPackedEntity->CopyPackedData( newbaseline );

	// If ent doesn't think it's in PVS, signal that it is
	contract_assert( u.m_pTo->last_entity <= ent );
	u.m_pTo->last_entity = ent;
	u.m_pTo->transmit_entity.set( ent );
}

static inline void HLTV_CopyExitingEnt( CEntityReadInfo &u )
{
	if ( !u.m_bAsDelta )  // Should never happen on a full update.
	{
		contract_assert( 0 ); // GetBaseLocalClient().validsequence = 0;
		ConMsg( "WARNING: CopyExitingEnt on full update.\n" );
		u.m_UpdateType = Failed;	// break out
		return;
	}

	CFrameSnapshot *pFromSnapshot =	u.m_pFrom->GetSnapshot();	// get from snapshot
	
	const int ent = u.m_nOldEntity;
	
	CFrameSnapshot *pSnapshot = u.m_pTo->GetSnapshot(); // get to snapshot
	
	// copy ent handle, serial numbers & class info
	contract_assert( ent < pFromSnapshot->m_nNumEntities );
	pSnapshot->m_pEntities[ent] = pFromSnapshot->m_pEntities[ent];
	
	contract_assert( pSnapshot->m_pEntities[ent].m_pPackedData != INVALID_PACKED_ENTITY_HANDLE );

	// increase PackedEntity reference counter
	PackedEntity *pEntity =	framesnapshotmanager->GetPackedEntity( *pSnapshot, ent );
	contract_assert( pEntity );
	pEntity->m_ReferenceCount++;


	contract_assert( u.m_pTo->last_entity <= ent );
	
	// mark flags as received
	u.m_pTo->last_entity = ent;
	u.m_pTo->transmit_entity.set( ent );
}


//-----------------------------------------------------------------------------
// Purpose: A svc_signonnum has been received, perform a client side setup
// Output : void CL_SignonReply
//-----------------------------------------------------------------------------
bool CClientState::hltv_SetSignonState ( int state, int count, const ks::net::CNETMsg_SignonState *msg )
{
	//	ConDMsg ("CL_SignonReply: %i\n", GetBaseLocalClient().signon);

	if ( !CClientState::SetSignonStateBase( state, count, msg ) )
		return false;
	
	contract_assert( m_nSignonState == state );

	switch ( m_nSignonState )
	{
		case SIGNONSTATE_CHALLENGE	:	break;
		case SIGNONSTATE_CONNECTED	:	{
											// allow longer timeout
											m_NetChannel->SetTimeout( SIGNON_TIME_OUT );

											m_NetChannel->Clear();
											// set user settings (rate etc)
											CNETMsg_SetConVar_t convars;
											Host_BuildUserInfoUpdateMessage( 0, &convars.convars.mut(), false );

											// also set all the userinfo vars that we will be modifying for accurate tracking
											SetLocalInfoConvarsForUpstreamConnection( convars.convars.mut(), true );

											m_NetChannel->SendNetMsg( convars );
										}
										break;

		case SIGNONSTATE_NEW		:	hltv_SendClientInfo();
										break;

		case SIGNONSTATE_PRESPAWN	:	break;
		
		case SIGNONSTATE_SPAWN		:	m_pHLTV->SignonComplete();
										break;

		case SIGNONSTATE_FULL		:	m_NetChannel->SetTimeout( tv_timeout.GetFloat() );
										// start new recording if autorecord is enabled
										if ( tv_autorecord.GetBool() )
										{
											m_pHLTV->m_DemoRecorder.StartAutoRecording();
											m_NetChannel->SetDemoRecorder( &m_pHLTV->m_DemoRecorder );
										}
										break;

		case SIGNONSTATE_CHANGELEVEL:	m_pHLTV->Changelevel( true );
										m_NetChannel->SetTimeout( SIGNON_TIME_OUT );  // allow 5 minutes timeout
										break;
	}

	if ( m_nSignonState >= SIGNONSTATE_CONNECTED )
	{
		// tell server that we entered now that state
		CNETMsg_SignonState_t signonState(  m_nSignonState, count );
		m_NetChannel->SendNetMsg( signonState );
	}

	return true;
}

void CClientState::hltv_SendClientInfo( void )
{
	CCLCMsg_ClientInfo_t info;

	info.send_table_crc = SendTable_GetCRC();
	info.server_count = m_nServerCount;
	info.is_hltv = true;
	info.friends_id = 0;
	// info.friends_name = "";

	// CheckOwnCustomFiles(); // load & verfiy custom player files

	// for ( int i=0; i< MAX_CUSTOM_FILES; i++ )
	//	info.custom_files.emplace_back( "" );

	m_NetChannel->SendNetMsg( info );
}


void CClientState::SendPacket()
{
	if ( !IsConnected() )
		return;

	if ( ( net_time < m_flNextCmdTime ) || !m_NetChannel->CanPacket() )  
		return;
	
	if ( IsActive() )
	{
		CNETMsg_Tick_t tick( m_nDeltaTick, host_frameendtime_computationduration, host_frametime_stddeviation, host_framestarttime_stddeviation );
		m_NetChannel->SendNetMsg( tick );
	}

	m_NetChannel->SendDatagram( nullptr );

	if ( IsActive() )
	{
		// use full update rate when active
		float commandInterval = (2.0f/3.0f) / m_pHLTV->GetSnapshotRate();
		float maxDelta = std::min( host_state.interval_per_tick, commandInterval );
		float delta = clamp( net_time - m_flNextCmdTime, 0.0f, maxDelta );
		m_flNextCmdTime = net_time + commandInterval - delta;
	}
	else
	{
		// during signon process send only 5 packets/second
		m_flNextCmdTime = net_time + ( 1.0f / 5.0f );
	}
}

bool CClientState::hltv_NETMsg_StringCmd(const ks::net::CNETMsg_StringCmd& msg)
{
	CNETMsg_StringCmd_t stringcmd( msg.command->c_str() );
	stringcmd.SetReliable( m_NetChannel->WasLastMessageReliable() );
	return m_pHLTV->SendNetMsg( stringcmd ); // relay to server
}

bool CClientState::hltv_NETMsg_SetConVar(const ks::net::CNETMsg_SetConVar& msg)
{
	if ( !CClientState::NETMsg_SetConVarBase( msg ) )
		return false;

	CNETMsg_SetConVar_t sendmsg;
	sendmsg.CopyFrom( msg );
	if ( sendmsg.convars->cvars.size() )
	{	// Make sure convars are expanded using dictionary
		for ( int iCV = 0; iCV < sendmsg.convars->cvars.size(); ++iCV )
		{
			ks::net::CMsg_CVars::CVar *convar = &sendmsg.convars.mut().cvars[ iCV ];
			NetMsgExpandCVarUsingDictionary( convar );
		}
	}
	sendmsg.SetReliable( m_NetChannel->WasLastMessageReliable() );
	return m_pHLTV->SendNetMsg( sendmsg ); // relay to server
}

bool CClientState::hltv_NETMsg_PlayerAvatarData( const ks::net::CNETMsg_PlayerAvatarData& msg )
{
	// Don't chain to the base client implementation
	return m_pHLTV->NETMsg_PlayerAvatarData( msg ); // relay to server
}

void CClientState::hltv_Clear()
{
	CClientState::ClearBase();

	m_pNewClientFrame = nullptr;
	m_pCurrentClientFrame = nullptr;

	eventid_hltv_status = -1;
	eventid_hltv_title = -1;
}

bool CClientState::hltv_SVCMsg_ServerInfo( const ks::net::CSVCMsg_ServerInfo& msg )
{
	// Reset client state
	Clear();

	// is server a HLTV proxy or demo file ?
	if ( !m_pHLTV->IsPlayingBack() )
	{
		if ( !msg.is_hltv )
		{
			ConMsg ( "Server (%s) is not a GOTV proxy.\n", m_NetChannel->GetAddress() );
			Disconnect();
			return false; 
		}	
	}

	// tell HLTV relay to clear everything
	m_pHLTV->StartRelay();

	// Process the message
	if ( !CClientState::SVCMsg_ServerInfoBase( msg ) )
	{
		Disconnect();
		return false;
	}

	m_StringTableContainer = m_pHLTV->m_StringTables;

	contract_assert( m_StringTableContainer->GetNumTables() == 0 ); // must be empty

	// relay uses normal string tables without a change history
	m_StringTableContainer->EnableRollback( false );

	// copy setting from HLTV client to HLTV server 
	m_pHLTV->m_nGameServerMaxClients = m_nMaxClients;
	m_pHLTV->serverclasses		= m_nServerClasses;
	m_pHLTV->serverclassbits	= m_nServerClassBits;
	m_pHLTV->m_nPlayerSlot		= m_nPlayerSlot;

	// copy other settings to HLTV server
	m_pHLTV->worldmapCRC		= msg.map_crc;
	m_pHLTV->clientDllCRC		= msg.client_crc;
	m_pHLTV->stringTableCRC		= CRC32_ConvertFromUnsignedLong( msg.string_table_crc );
	m_pHLTV->m_flTickInterval	= msg.tick_interval;

	host_state.interval_per_tick = msg.tick_interval;

	V_strncpy( m_pHLTV->m_szMapname, msg.map_name->c_str(), sizeof(m_pHLTV->m_szMapname) );
	V_strncpy( m_pHLTV->m_szSkyname, msg.sky_name->c_str(), sizeof(m_pHLTV->m_szSkyname) );

	return true;
}

bool CClientState::hltv_SVCMsg_ClassInfo( const ks::net::CSVCMsg_ClassInfo& msg )
{
	if ( !msg.create_on_client )
	{
		ConMsg("HLTV SendTable CRC differs from server.\n");
		Disconnect();
		return false;
	}

	// Create all of the send tables locally
	DataTable_CreateClientTablesFromServerTables();

	// Now create all of the server classes locally, too
	DataTable_CreateClientClassInfosFromServerClasses( this );

	LinkClasses();	// link server and client classes

#if defined(DEDICATED)
	bool bAllowMismatches = false;
#else
	bool bAllowMismatches = ( g_pClientDemoPlayer && g_pClientDemoPlayer->IsPlayingBack() );
#endif
	if ( !RecvTable_CreateDecoders( serverGameDLL->GetStandardSendProxies(), bAllowMismatches ) ) // create receive table decoders
	{
		Host_EndGame( true, "CL_ParseClassInfo_EndClasses: CreateDecoders failed.\n" );
		return false;
	}

	return true;
}

void CClientState::hltv_PacketEnd( void )
{
	// did we get a snapshot with this packet ?
	if ( m_pNewClientFrame )
	{
		// if so, add a new frame to HLTV
		m_pCurrentClientFrame = m_pHLTV->AddNewFrame( m_pNewClientFrame );
		m_pNewClientFrame->DeleteThis(); // release own refernces
		m_pNewClientFrame = nullptr;
	}
}

bool CClientState::hltv_HookClientStringTable( char const *tableName )
{
	INetworkStringTable *table = GetStringTable( tableName );
	if ( !table )
		return false;

	// Hook instance baseline table
	if ( !V_strcasecmp( tableName, INSTANCE_BASELINE_TABLENAME ) )
	{
		table->SetStringChangedCallback( m_pHLTV,  HLTV_Callback_InstanceBaseline );
		return true;
	}

	return false;
}

void CClientState::hltv_InstallStringTableCallback( char const *tableName )
{
	INetworkStringTable *table = GetStringTable( tableName );

	if ( !table )
		return;

	// Hook instance baseline table
	if ( !V_strcasecmp( tableName, INSTANCE_BASELINE_TABLENAME ) )
	{
		table->SetStringChangedCallback( m_pHLTV,  HLTV_Callback_InstanceBaseline );
		return;
	}
}

bool CClientState::hltv_SVCMsg_SetView( const ks::net::CSVCMsg_SetView& msg )
{
	if ( !CClientState::SVCMsg_SetViewBase( msg ) )
		return false;

	CSVCMsg_SetView_t sendmsg;
	sendmsg.CopyFrom( msg );
	sendmsg.SetReliable( m_NetChannel->WasLastMessageReliable() );
	return m_pHLTV->SendNetMsg( sendmsg );
}

bool CClientState::hltv_SVCMsg_VoiceInit( const ks::net::CSVCMsg_VoiceInit& msg )
{
	CSVCMsg_VoiceInit_t sendmsg;
	sendmsg.CopyFrom( msg );
	sendmsg.SetReliable( m_NetChannel->WasLastMessageReliable() );
	return m_pHLTV->SendNetMsg( sendmsg ); // relay to server
}

bool CClientState::hltv_SVCMsg_VoiceData( const ks::net::CSVCMsg_VoiceData &msg )
{   									 
	CSVCMsg_VoiceData_t sendmsg;
	sendmsg.CopyFrom( msg );
	sendmsg.SetReliable( m_NetChannel->WasLastMessageReliable() );
	return m_pHLTV->SendNetMsg( sendmsg ); // relay to server
}

bool CClientState::hltv_SVCMsg_EncryptedData( const ks::net::CSVCMsg_EncryptedData& msg )
{   									 
	CSVCMsg_EncryptedData_t sendmsg;
	sendmsg.CopyFrom( msg );
	sendmsg.SetReliable( m_NetChannel->WasLastMessageReliable() );
	return m_pHLTV->SendNetMsg( sendmsg ); // relay to server
}

bool CClientState::hltv_SVCMsg_Sounds(const ks::net::CSVCMsg_Sounds& msg)
{
	CSVCMsg_Sounds_t sendmsg;
	sendmsg.CopyFrom( msg );
	sendmsg.SetReliable( m_NetChannel->WasLastMessageReliable() );
	return m_pHLTV->SendNetMsg( sendmsg ); // relay to server
}

bool CClientState::hltv_SVCMsg_Prefetch( const ks::net::CSVCMsg_Prefetch& msg )
{
	CSVCMsg_Prefetch_t sendmsg;
	sendmsg.CopyFrom( msg );
	sendmsg.SetReliable( m_NetChannel->WasLastMessageReliable() );
	return m_pHLTV->SendNetMsg( sendmsg ); // relay to server
}

bool CClientState::hltv_SVCMsg_FixAngle( const ks::net::CSVCMsg_FixAngle& msg )
{
	CSVCMsg_FixAngle_t sendmsg;
	sendmsg.CopyFrom( msg );
	sendmsg.SetReliable( m_NetChannel->WasLastMessageReliable() );
	return m_pHLTV->SendNetMsg( sendmsg ); // relay to server
}

bool CClientState::hltv_SVCMsg_CrosshairAngle( const ks::net::CSVCMsg_CrosshairAngle& msg )
{
	CSVCMsg_CrosshairAngle_t sendmsg;
	sendmsg.CopyFrom( msg );
	sendmsg.SetReliable( m_NetChannel->WasLastMessageReliable() );
	return m_pHLTV->SendNetMsg( sendmsg ); // relay to server
}

bool CClientState::hltv_SVCMsg_BSPDecal( const ks::net::CSVCMsg_BSPDecal& msg )
{
	CSVCMsg_BSPDecal_t sendmsg;
	sendmsg.CopyFrom( msg );
	sendmsg.SetReliable( m_NetChannel->WasLastMessageReliable() );
	return m_pHLTV->SendNetMsg( sendmsg ); // relay to server
}

bool CClientState::hltv_SVCMsg_GameEvent( const ks::net::CSVCMsg_GameEvent& msg )
{
	const char *pszName = msg.event_name->c_str();

	bool bDontForward = false;

	if ( msg.eventid == eventid_hltv_status || V_strcmp( pszName, "hltv_status" ) == 0 )
	{
		IGameEvent *event = g_GameEventManager.UnserializeEvent( msg );
		m_pHLTV->m_nGlobalSlots = event->GetInt("slots");
		m_pHLTV->m_nGlobalProxies = event->GetInt("proxies");
		m_pHLTV->m_nGlobalClients = event->GetInt("clients");
		m_pHLTV->m_nExternalTotalViewers = event->GetInt( "externaltotal" );
		m_pHLTV->m_nExternalLinkedViewers = event->GetInt( "externallinked" );
		
		char const *szMasterAddress = event->GetString("master");
		if ( szMasterAddress && *szMasterAddress )
			m_pHLTV->m_RootServer.SetFromString( szMasterAddress );
		else if ( m_pHLTV->m_RootServer.IsValid() )
			m_pHLTV->m_RootServer.Clear();

		g_GameEventManager.FreeEvent( event );
		bDontForward = true;
	}
	else if ( msg.eventid == eventid_hltv_title || V_strcmp( pszName, "hltv_title" ) == 0 )
	{
		// ignore title messages
		bDontForward = true;
	}

	if ( bDontForward )
		return true;

	// forward event
	CSVCMsg_GameEvent_t sendmsg;
	sendmsg.CopyFrom( msg );
	sendmsg.SetReliable( m_NetChannel->WasLastMessageReliable() );

	return m_pHLTV->SendNetMsg( sendmsg ); // relay to server
}

bool CClientState::hltv_SVCMsg_GameEventList( const ks::net::CSVCMsg_GameEventList& msg )
{
	if ( !CClientState::SVCMsg_GameEventListBase( msg ) )
		return false;

	// cache off the eventids for hltv_status and hltv_title
	CGameEventDescriptor *pDescriptor_hltv_status = g_GameEventManager.GetEventDescriptor( "hltv_status" );
	CGameEventDescriptor *pDescriptor_hltv_title = g_GameEventManager.GetEventDescriptor( "hltv_title" );

	if ( pDescriptor_hltv_status )
	{
		eventid_hltv_status = pDescriptor_hltv_status->eventid;
	}
	if ( pDescriptor_hltv_title )
	{
		eventid_hltv_title = pDescriptor_hltv_title->eventid;
	}

	CSVCMsg_GameEventList_t sendmsg;
	sendmsg.CopyFrom( msg );
	sendmsg.SetReliable( m_NetChannel->WasLastMessageReliable() );
	return m_pHLTV->SendNetMsg( sendmsg ); // relay to server
}

bool CClientState::hltv_SVCMsg_UserMessage( const ks::net::CSVCMsg_UserMessage& msg )
{
	CSVCMsg_UserMessage_t sendmsg;
	sendmsg.CopyFrom( msg );
	sendmsg.SetReliable( m_NetChannel->WasLastMessageReliable() );
	return m_pHLTV->SendNetMsg( sendmsg ); // relay to server
}

bool CClientState::hltv_SVCMsg_EntityMsg( const ks::net::CSVCMsg_EntityMsg& msg )
{
	CSVCMsg_EntityMsg_t sendmsg;
	sendmsg.CopyFrom( msg );
	sendmsg.SetReliable( m_NetChannel->WasLastMessageReliable() );
	return m_pHLTV->SendNetMsg( sendmsg ); // relay to server
}

bool CClientState::hltv_SVCMsg_Menu( const ks::net::CSVCMsg_Menu& msg )
{
	CSVCMsg_Menu_t sendmsg;
	sendmsg.CopyFrom( msg );
	sendmsg.SetReliable( m_NetChannel->WasLastMessageReliable() );
	return m_pHLTV->SendNetMsg( sendmsg ); // relay to server
}

bool CClientState::hltv_SVCMsg_PacketEntities( const ks::net::CSVCMsg_PacketEntities &msg )
{
	CClientFrame *oldFrame = nullptr;

	if ( msg.is_delta )
	{
		if ( GetServerTickCount() == msg.delta_from )
		{
			Host_Error( "Update self-referencing, connection dropped.\n" );
			return false;
		}

		// Otherwise, mark where we are valid to and point to the packet entities we'll be updating from.
		oldFrame = m_pHLTV->GetClientFrame( msg.delta_from );
	}

	// create new empty snapshot
	CFrameSnapshot* pSnapshot = framesnapshotmanager->CreateEmptySnapshot(
		GetServerTickCount(), msg.max_entries );

	contract_assert( m_pNewClientFrame == nullptr );
	
	m_pNewClientFrame = new CClientFrame( pSnapshot );

	contract_assert( msg.baseline >= 0 && msg.baseline < 2 );

	if ( msg.update_baseline )
	{
		// server requested to use this snapshot as baseline update
		int nUpdateBaseline = (msg.baseline == 0) ? 1 : 0;
		CopyEntityBaseline( msg.baseline, nUpdateBaseline );

		// send new baseline acknowledgement(as reliable)
		CCLCMsg_BaselineAck_t baseline;
		baseline.baseline_tick = GetServerTickCount();
		baseline.baseline_nr = msg.baseline;
		m_NetChannel->SendNetMsg( baseline, true );
	}

	// copy classes and serial numbers from current frame
	if ( m_pCurrentClientFrame )
	{
		CFrameSnapshot* pLastSnapshot = m_pCurrentClientFrame->GetSnapshot();
		CFrameSnapshotEntry *pEntry = pSnapshot->m_pEntities;
		CFrameSnapshotEntry *pLastEntry = pLastSnapshot->m_pEntities;

		contract_assert( pLastSnapshot->m_nNumEntities <= pSnapshot->m_nNumEntities );

		for ( int i = 0; i<pLastSnapshot->m_nNumEntities; i++ )
		{
			pEntry->m_nSerialNumber = pLastEntry->m_nSerialNumber; 
			pEntry->m_pClass = pLastEntry->m_pClass;

			pEntry++;
			pLastEntry++;
		}
	}

	CEntityReadInfo u;
	bf_read entityBuf( msg.entity_data->data(), msg.entity_data->size() );
	u.m_pBuf = &entityBuf;
	u.m_pFrom = oldFrame;
	u.m_pTo = m_pNewClientFrame;
	u.m_bAsDelta = msg.is_delta;
	u.m_nHeaderCount = msg.updated_entries;
	u.m_nBaseline = msg.baseline;
	u.m_bUpdateBaselines = msg.update_baseline;

	ReadPacketEntities( u );

	// adjust reference count to be 1
	pSnapshot->ReleaseReference();

	return CClientState::SVCMsg_PacketEntitiesBase( msg );
}

bool CClientState::hltv_SVCMsg_TempEntities( const ks::net::CSVCMsg_TempEntities &msg )
{
	CSVCMsg_TempEntities_t copy;
	copy.CopyFrom( msg );
	copy.SetReliable( m_NetChannel->WasLastMessageReliable() );
	return m_pHLTV->SendNetMsg( copy ); // relay to server
}

bool CClientState::hltv_SVCMsg_PaintmapData( const ks::net::CSVCMsg_PaintmapData& msg )
{
	CSVCMsg_PaintmapData_t sendmsg;
	sendmsg.CopyFrom( msg );
	sendmsg.SetReliable( m_NetChannel->WasLastMessageReliable() );
	return m_pHLTV->SendNetMsg( sendmsg ); // relay to server
}


void CClientState::ReadEnterPVS( CEntityReadInfo &u )
{
	int iClass = u.m_pBuf->ReadUBitLong( m_nServerClassBits );

	int iSerialNum = u.m_pBuf->ReadUBitLong( NUM_NETWORKED_EHANDLE_SERIAL_NUMBER_BITS );

	CopyNewEntity( u, iClass, iSerialNum );

	if ( u.m_nNewEntity == u.m_nOldEntity ) // that was a recreate
		u.NextOldEntity();
}

void CClientState::ReadLeavePVS( CEntityReadInfo &u )
{
	// do nothing, this entity was removed
	contract_assert( !u.m_pTo->transmit_entity[u.m_nOldEntity] );

	if ( u.m_UpdateFlags & FHDR_DELETE )
	{
		CFrameSnapshot *pSnapshot = u.m_pTo->GetSnapshot();
		CFrameSnapshotEntry *pEntry = &pSnapshot->m_pEntities[u.m_nOldEntity];

		// clear entity references
		pEntry->m_nSerialNumber = -1;
		pEntry->m_pClass = nullptr;
		contract_assert( pEntry->m_pPackedData == INVALID_PACKED_ENTITY_HANDLE );
	}

	u.NextOldEntity();

}

void CClientState::ReadDeltaEnt( CEntityReadInfo &u )
{
	const int i = u.m_nNewEntity;
	CFrameSnapshot *pFromSnapshot =	u.m_pFrom->GetSnapshot();

	CFrameSnapshot *pSnapshot = u.m_pTo->GetSnapshot();

	contract_assert( i < pFromSnapshot->m_nNumEntities );
	pSnapshot->m_pEntities[i] = pFromSnapshot->m_pEntities[i];
	
	PackedEntity *pToPackedEntity = framesnapshotmanager->CreatePackedEntity( pSnapshot, i );

	// WARNING! get pFromPackedEntity after new pPackedEntity has been created, otherwise pointer may be wrong
	PackedEntity *pFromPackedEntity = framesnapshotmanager->GetPackedEntity( *pFromSnapshot, i );

	pToPackedEntity->SetServerAndClientClass( pFromPackedEntity->m_pServerClass, pFromPackedEntity->m_pClientClass );

	// create a copy of the pFromSnapshot ChangeFrameList
	CChangeFrameList* pChangeFrame = pFromPackedEntity->GetChangeFrameList()->Copy();
	pToPackedEntity->SetChangeFrameList( pChangeFrame );

	// Make space for the baseline data.
	SerializedEntityHandle_t fromEntity = pFromPackedEntity->GetPackedData();

	SerializedEntityHandle_t outEntity = g_pSerializedEntities->AllocateSerializedEntity(__FILE__, __LINE__);

	std::vector< int > changedProps;

	RecvTable_ReadFieldList( pToPackedEntity->m_pClientClass->m_pRecvTable, *u.m_pBuf, u.m_DecodeEntity, -1, false );

	// decode baseline, is compressed against zero values 
	RecvTable_MergeDeltas( pToPackedEntity->m_pClientClass->m_pRecvTable,
		fromEntity, u.m_DecodeEntity, outEntity, -1, &changedProps );

	// update change tick in ChangeFrameList
	if ( pChangeFrame )
	{
		pChangeFrame->SetChangeTick( changedProps.data(), std::ssize( changedProps ), pSnapshot->m_nTickCount );
	}

	// store as normal
	pToPackedEntity->SetPackedData( outEntity );

	u.m_pTo->last_entity = u.m_nNewEntity;
	u.m_pTo->transmit_entity.set( u.m_nNewEntity );

	u.NextOldEntity();
}

void CClientState::ReadPreserveEnt( CEntityReadInfo &u )
{
	HLTV_CopyExitingEnt( u );
	
	u.NextOldEntity();
}

void CClientState::hltv_ReadDeletions( CEntityReadInfo &u )
{
	int nBase = -1;
	int nCount = u.m_pBuf->ReadUBitVar();
	for ( int i = 0; i < nCount; ++i )
	{
		const unsigned int nDelta = u.m_pBuf->ReadUBitVar();
		if ( u.m_pBuf->IsOverflowed() || nDelta < 1 || nDelta > unsigned( MAX_EDICTS ) )
		{
			Host_Error( "ReadDeletions: bad slot delta %u\n", nDelta );
			return;
		}
		const int nSlot = nBase + int( nDelta );
		if ( nSlot >= MAX_EDICTS || nSlot >= u.m_pTo->GetSnapshot()->m_nNumEntities || u.m_pTo->transmit_entity[nSlot] )
		{
			Host_Error( "ReadDeletions: bad slot %d\n", nSlot );
			return;
		}

		CFrameSnapshot *pSnapshot = u.m_pTo->GetSnapshot();
		CFrameSnapshotEntry *pEntry = &pSnapshot->m_pEntities[nSlot];

		// clear entity references
		pEntry->m_nSerialNumber = -1;
		pEntry->m_pClass = nullptr;
		contract_assert( pEntry->m_pPackedData == INVALID_PACKED_ENTITY_HANDLE );
		
		nBase = nSlot;
	}
}

// Returns false if you should stop reading entities.
inline static bool CL_DetermineUpdateType( CEntityReadInfo &u )
{
	if ( !u.m_bIsEntity || ( u.m_nNewEntity > u.m_nOldEntity ) )
	{
		// If we're at the last entity, preserve whatever entities followed it in the old packet.
		// If newnum > oldnum, then the server skipped sending entities that it wants to leave the state alone for.
		if ( !u.m_pFrom	 || ( u.m_nOldEntity > u.m_pFrom->last_entity ) )
		{
			contract_assert( !u.m_bIsEntity );
			u.m_UpdateType = Finished;
			return false;
		}

		// Preserve entities until we reach newnum (ie: the server didn't send certain entities because
		// they haven't changed).
		u.m_UpdateType = PreserveEnt;
	}
	else
	{
		if( u.m_UpdateFlags & FHDR_ENTERPVS )
		{
			u.m_UpdateType = EnterPVS;
		}
		else if( u.m_UpdateFlags & FHDR_LEAVEPVS )
		{
			u.m_UpdateType = LeavePVS;
		}
		else
		{
			u.m_UpdateType = DeltaEnt;
		}
	}

	return true;
}

static inline void CL_ParseDeltaHeader( CEntityReadInfo &u )
{
	u.m_UpdateFlags = FHDR_ZERO;

	u.m_nNewEntity = u.m_nHeaderBase + 1 + u.m_pBuf->ReadUBitVar();
	if ( u.m_nNewEntity < 0 || u.m_nNewEntity >= MAX_EDICTS )
	{
		Host_Error( "CL_ParseDeltaHeader: bad entity index %d\n", u.m_nNewEntity );
		// Host_Error can return: stop reading headers and fail the overflow check at the end.
		u.m_pBuf->SetOverflowFlag();
		u.m_nHeaderCount = 0;
		u.m_bIsEntity = false;
		u.m_nNewEntity = ENTITY_SENTINEL;
		return;
	}


	u.m_nHeaderBase = u.m_nNewEntity;

	// leave pvs flag
	if ( u.m_pBuf->ReadOneBit() == 0 )
	{
		// enter pvs flag
		if ( u.m_pBuf->ReadOneBit() != 0 )
		{
			u.m_UpdateFlags |= FHDR_ENTERPVS;
		}
	}
	else
	{
		u.m_UpdateFlags |= FHDR_LEAVEPVS;

		// Force delete flag
		if ( u.m_pBuf->ReadOneBit() != 0 )
		{
			u.m_UpdateFlags |= FHDR_DELETE;
		}
	}
	// Output the bitstream...
}


void CClientState::hltv_ReadPacketEntities( CEntityReadInfo &u )
{
	// Loop until there are no more entities to read

	u.NextOldEntity();

	while ( u.m_UpdateType < Finished )
	{
		u.m_nHeaderCount--;

		u.m_bIsEntity = ( u.m_nHeaderCount >= 0 ) ? true : false;

		if ( u.m_bIsEntity  )
		{
			CL_ParseDeltaHeader( u );
		}

		u.m_UpdateType = PreserveEnt;

		while( u.m_UpdateType == PreserveEnt )
		{
			// Figure out what kind of an update this is.
			if( CL_DetermineUpdateType( u ) )
			{
				switch( u.m_UpdateType )
				{
				case EnterPVS:		ReadEnterPVS( u );
					break;

				case LeavePVS:		ReadLeavePVS( u );
					break;

				case DeltaEnt:		ReadDeltaEnt( u );
					break;

				case PreserveEnt:	ReadPreserveEnt( u );
					break;

				default:			DevMsg(1, "ReadPacketEntities: unknown updatetype %i\n", u.m_UpdateType );
					break;
				}
			}
		}
	}

	// Now process explicit deletes 
	if ( u.m_bAsDelta && u.m_UpdateType == Finished )
	{
		hltv_ReadDeletions( u );
	}

	// Something didn't parse...
	if ( u.m_pBuf->IsOverflowed() )							
	{	
		Host_Error ( "CL_ParsePacketEntities:  buffer read overflow\n" );
	}

	// If we get an uncompressed packet, then the server is waiting for us to ack the validsequence
	// that we got the uncompressed packet on. So we stop reading packets here and force ourselves to
	// send the clc_move on the next frame.

	if ( !u.m_bAsDelta )
	{
		m_flNextCmdTime = 0.0; // answer ASAP to confirm full update tick
	} 
}

int CClientState::hltv_GetConnectionRetryNumber() const
{
	if ( tv_autoretry.GetBool() )
	{
		// in autoretry mode try extra long
		return CL_CONNECTION_RETRIES * 4;
	}

	return CClientState::GetConnectionRetryNumberBase();
}

void CClientState::hltv_ConnectionCrashed(const char *reason)
{
	CClientState::ConnectionCrashedBase( reason );

	if ( tv_autoretry.GetBool() && m_Remote.Count() > 0 )
	{
		Cbuf_AddText( Cbuf_GetCurrentPlayer(), va( "tv_relay %s\n", m_Remote.Get( 0 ).m_szRetryAddress.c_str() ) );
	}
}

void CClientState::hltv_ConnectionClosing( const char *reason )
{
	CClientState::ConnectionClosingBase( reason );

	if ( tv_autoretry.GetBool() && m_Remote.Count() > 0 )
	{
		Cbuf_AddText( Cbuf_GetCurrentPlayer(), va( "tv_relay %s\n", m_Remote.Get( 0 ).m_szRetryAddress.c_str() ) );
	}
}

void CClientState::hltv_Disconnect( bool bShowMainMenu /* = true */ )
{
	CClientState::DisconnectBase( bShowMainMenu );

	// Update hibernation state on the main server which controls hibernation and shutdown criteria
	sv.UpdateHibernationState();

	// Shutdown if we are an official relay
	if ( serverGameDLL && serverGameDLL->IsValveDS() && !sv.IsActive() )
	{
		Msg( "Official relay disconnected and shutting down...\n" );
		Cbuf_AddText( CBUF_SERVER, "quit;\n" );
	}
}

void CClientState::hltv_RunFrame()
{
	CClientState::RunFrameBase();

	if ( m_NetChannel && m_NetChannel->IsTimedOut() && IsConnected() )
	{
		ConMsg ("\nGOTV connection timed out.\n");
		Disconnect();
		return;
	}

	UpdateStats();
}

void CClientState::SetLocalInfoConvarsForUpstreamConnection( ks::net::CMsg_CVars &cvars, bool bMaxSlots )
{
	int proxies, slots, clients;

	m_pHLTV->GetRelayStats( proxies, slots, clients );

	extern ConVar tv_maxclients_relayreserved;
	int numSlots = m_pHLTV->GetMaxClients();
	if ( !numSlots && bMaxSlots )
	{
		extern ConVar tv_maxclients;
		numSlots = tv_maxclients.GetInt();
	}
	if ( tv_maxclients_relayreserved.GetInt() > 0 )
		numSlots -= tv_maxclients_relayreserved.GetInt();
	numSlots = std::max( 0, numSlots );

	int numClients = m_pHLTV->GetNumClients();
	if ( numClients > numSlots )
		numSlots = numClients;

	proxies += 1; // add self to number of proxies
	slots += numSlots;	// add own slots
	clients += numClients; // add own clients

	// let server know that we are a proxy server and all our stats
	NetMsgSetCVarUsingDictionary( &cvars.cvars.emplace_back(), "tv_relay", "1" );
	NetMsgSetCVarUsingDictionary( &cvars.cvars.emplace_back(), "hltv_proxies", va( "%d", proxies ) );
	NetMsgSetCVarUsingDictionary( &cvars.cvars.emplace_back(), "hltv_clients", va( "%d", clients ) );
	NetMsgSetCVarUsingDictionary( &cvars.cvars.emplace_back(), "hltv_slots", va( "%d", slots ) );
	
	static ConVarRef ipname_relay( "ip_relay" );	// Override relay IP for NAT hosts
	netadr_t netAdrHltvRelay( net_local_adr );
	if ( ipname_relay.IsValid() && ipname_relay.GetString()[0] )
	{
		netadr_t netAdrIpRelay;
		NET_StringToAdr( ipname_relay.GetString(), &netAdrIpRelay );
		if ( !netAdrIpRelay.IsLoopback() && !netAdrIpRelay.IsLocalhost() &&
			netAdrIpRelay.IsBaseAdrValid() )
		{
			// Good address specified in ipname_relay
			netAdrHltvRelay = netAdrIpRelay;
		}
	}
	NetMsgSetCVarUsingDictionary( &cvars.cvars.emplace_back(), "hltv_addr", va( "%s:%u", netAdrHltvRelay.ToString( true ), m_pHLTV->GetUDPPort() ) );
}

void CClientState::UpdateStats()
{
	if ( m_nSignonState < SIGNONSTATE_FULL )
	{
		m_fNextSendUpdateTime = 0.0f;
		return;
	}

	if ( m_fNextSendUpdateTime > net_time )
		return;

	m_fNextSendUpdateTime = net_time + 8.0f;

	CNETMsg_SetConVar_t conVars;
	SetLocalInfoConvarsForUpstreamConnection( conVars.convars.mut() );
	m_NetChannel->SendNetMsg( conVars );
}
