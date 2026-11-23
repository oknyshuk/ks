// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

#include "mm_framework.h"
#include "mm_netmsgcontroller.h"

#include "matchsystem.h"

#include "mm_title_main.h"

// Stress testing events listeners every frame
ConVar mm_events_listeners_validation( "mm_events_listeners_validation", "0", FCVAR_DEVELOPMENTONLY );


//
// Implementation
//

IMatchFramework::IMatchFramework() :
	m_pMatchSession( nullptr ),
	m_bJoinTeamSession( false ),
	m_pTeamSessionSettings( nullptr )
{
}

IMatchFramework::~IMatchFramework()
{
	;
}

InitReturnVal_t IMatchFramework::Init()
{
	InitReturnVal_t ret = INIT_OK;

	ret = MM_Title_Init();
	if ( ret != INIT_OK )
		return ret;

	return INIT_OK;
}

void IMatchFramework::Shutdown()
{
	// Shutdown event system
	g_pMatchEventsSubscription->Shutdown();

	// Shutdown the title
	MM_Title_Shutdown();
}

void IMatchFramework::RunFrame()
{
	// Run frame listeners validation if requested
	if ( mm_events_listeners_validation.GetBool() )
	{
		g_pMatchEventsSubscription->BroadcastEvent( new KeyValues( "mm_events_listeners_validation" ) );
	}


	// Let the network mgr run
	g_pConnectionlessLanMgr->Update();

	// Let the match session run
	if ( m_pMatchSession )
		m_pMatchSession->Update();

	// Let the match title run frame
	g_pIMatchTitle->RunFrame();

	if ( m_bJoinTeamSession )
	{
		m_bJoinTeamSession = false;
		MatchSession( m_pTeamSessionSettings );
		m_pTeamSessionSettings->deleteThis();
		m_pTeamSessionSettings = nullptr;
	}
}

IMatchExtensions * IMatchFramework::GetMatchExtensions()
{
	return g_pMatchExtensions;
}

IMatchEventsSubscription * IMatchFramework::GetEventsSubscription()
{
	return g_pMatchEventsSubscription;
}

IMatchTitle * IMatchFramework::GetMatchTitle()
{
	return g_pIMatchTitle;
}

IMatchTitleGameSettingsMgr * IMatchFramework::GetMatchTitleGameSettingsMgr()
{
	return g_pIMatchTitleGameSettingsMgr;
}

IMatchNetworkMsgController * IMatchFramework::GetMatchNetworkMsgController()
{
	return g_pMatchNetMsgControllerBase;
}

IMatchSystem * IMatchFramework::GetMatchSystem()
{
	return g_pMatchSystem;
}

void IMatchFramework::ApplySettings( KeyValues* keyValues )
{
	g_pMatchExtensions->GetIServerGameDLL()->ApplyGameSettings( keyValues );
}


IMatchSession *IMatchFramework::GetMatchSession()
{
	return m_pMatchSession;
}

void IMatchFramework::CreateSession( KeyValues *pSettings )
{
	DevMsg( "CreateSession: \n");
	KeyValuesDumpAsDevMsg( pSettings );

	if ( !pSettings )
		return;

	IMatchSession *pMatchSessionNew = nullptr;

	//
	// Analyze the type of session requested to create
	//

	char const *szNetwork = pSettings->GetString( "system/network", "offline" );


	//
	// Process create session request
	//
	if ( !V_stricmp( "offline", szNetwork ) )
	{
		pMatchSessionNew = new IMatchSession( pSettings );
	}
	else
	{
		Warning( "CreateSession: online sessions are not supported, use direct connect or LAN\n" );
	}

	if ( pMatchSessionNew )
	{
		CloseSession();
		m_pMatchSession = pMatchSessionNew;
	}
}

void IMatchFramework::MatchSession( KeyValues *pSettings )
{
	if ( !pSettings )
		return;

	DevMsg( "MatchSession: \n");
	KeyValuesDumpAsDevMsg( pSettings );

	// Client-side matchmaking only exists for online sessions; "joininvitesession" was always a no-op.
	if ( V_stricmp( "joininvitesession", pSettings->GetString( "options/action", "" ) ) )
		Warning( "MatchSession: online sessions are not supported, use direct connect or LAN\n" );
}


void IMatchFramework::CloseSession()
{
	// Destroy the session
	if ( m_pMatchSession )
	{
		IMatchSession *pMatchSession = m_pMatchSession;
		m_pMatchSession = nullptr;
		pMatchSession->Destroy();

		g_pMatchEventsSubscription->BroadcastEvent( new KeyValues( "OnMatchSessionUpdate", "state", "closed" ) );
	}
}

bool IMatchFramework::IsOnlineGame( void )
{
	IMatchSession *pMatchSession = GetMatchSession();

	if ( pMatchSession ) 
	{
		KeyValues* kv = pMatchSession->GetSessionSettings();
		if ( kv )
		{
			char const *szMode = kv->GetString( "system/network", nullptr );
			if ( szMode && !V_stricmp( "LIVE", szMode ) )
			{
				return true;
			}
		}
	}
	return false;
}

void IMatchFramework::UpdateTeamProperties( KeyValues *pTeamProperties )
{
	if ( IMatchSession *pMatchSession = GetMatchSession() )
	{
		pMatchSession->UpdateTeamProperties( pTeamProperties );
	}
}

void IMatchFramework::OnEvent( KeyValues *pEvent )
{
	char const *szEvent = pEvent->GetName();

	if ( !V_stricmp( "mmF->CloseSession", szEvent ) )
	{
		CloseSession();
		return;
	}
	else if ( !V_stricmp( "OnMatchSessionUpdate", szEvent ) )
	{	
		KeyValues *pUpdate = pEvent->FindKey( "update" );
		
		if ( pUpdate )
		{
			const char *pAction = pUpdate->GetString( "options/action", "" );
			if ( !V_stricmp( "joinsession", pAction ) )
			{
				KeyValues *pTeamMembers = pUpdate->FindKey( "teamMembers" );

				if ( pTeamMembers )
				{
					// Received console team match settings from host
					// Find what team we are on

					int numPlayers = pTeamMembers->GetInt( "numPlayers" );
					int playerTeam = -1;

					int activeUer = XBX_GetPrimaryUserId();
					IPlayerLocal *player = g_pPlayerManager->GetLocalPlayer( activeUer );
					uint64 localPlayerId = player->GetXUID();

					for ( int i = 0; i < numPlayers; i++ )
					{
						KeyValues *pTeamPlayer = pTeamMembers->FindKey( CFmtStr( "player%d", i ) );
						uint64 playerId = pTeamPlayer->GetUint64( "xuid" );

						if ( playerId == localPlayerId )
						{
							int team = pTeamPlayer->GetInt( "team" );
							DevMsg( "Adding player %llu to team %d\n", playerId, team );
							playerTeam = team;
							break;
						}
					}
				
					m_pTeamSessionSettings = pUpdate->MakeCopy();
					m_pTeamSessionSettings->SetName( "settings ");

					// Delete the "teamMembers" key
					m_pTeamSessionSettings->RemoveSubKey( m_pTeamSessionSettings->FindKey( "teamMembers" ) );

					// Add "conteam" value
					m_pTeamSessionSettings->SetInt( "conteam", playerTeam );

					// Add the "sessionHostDataUnpacked" key
					KeyValues *pSessionHostDataSrc = pUpdate->FindKey( "sessionHostDataUnpacked" );
					if ( pSessionHostDataSrc )
					{
						KeyValues *pSessionHostDataDst = m_pTeamSessionSettings->CreateNewKey();
						pSessionHostDataDst->SetName( "sessionHostDataUnpacked" );
					
						pSessionHostDataSrc->CopySubkeys( pSessionHostDataDst );
					}

					m_bJoinTeamSession = true;
				}
			}
		}
	}

	//
	// Delegate to the managers
	//
	if ( g_pPlayerManager )
		g_pPlayerManager->OnEvent( pEvent );

	//
	// Delegate to the title
	//
	MM_Title_OnEvent( pEvent );

	//
	// Delegate to the session
	//
	if ( m_pMatchSession )
		m_pMatchSession->OnEvent( pEvent );
}

void IMatchFramework::SetCurrentMatchSession( IMatchSession *pNewMatchSession )
{
	m_pMatchSession = pNewMatchSession;
}

//-----------------------------------------------------------------------------
import ks.core.dbg;
import ks.core.platform;
import ks.core.threadtools;
import ks.core.types;
import ks.tier1.convar;
import ks.tier1.fmtstr;
import ks.tier1.iappsystem;
import ks.tier1.iconvar;
import ks.tier1.keyvalues;
import ks.tier1.strtools;
