#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.platform;
import ks.tier1.byte_writer;
import ks.tier1.netadr;
import ks.tier1.text_writer;

class CRConServer;

typedef unsigned int ra_listener_id;
const ra_listener_id INVALID_LISTENER_ID = 0xffffffff;



// enumerations for writing out the requests
enum ServerDataRequestType_t
{
	SERVERDATA_REQUESTVALUE,
	SERVERDATA_SETVALUE,
	SERVERDATA_EXECCOMMAND,
	SERVERDATA_AUTH, // special RCON command to authenticate a connection
	SERVERDATA_VPROF, // subscribe to a vprof stream
	SERVERDATA_REMOVE_VPROF, // unsubscribe from a vprof stream
	SERVERDATA_TAKE_SCREENSHOT,
	SERVERDATA_SEND_CONSOLE_LOG,
	SERVERDATA_SEND_REMOTEBUG,
};

enum ServerDataResponseType_t
{
	SERVERDATA_RESPONSE_VALUE = 0,
	SERVERDATA_UPDATE,
	SERVERDATA_AUTH_RESPONSE,
	SERVERDATA_VPROF_DATA,
	SERVERDATA_VPROF_GROUPS,
	SERVERDATA_SCREENSHOT_RESPONSE,
	SERVERDATA_CONSOLE_LOG_RESPONSE,
	SERVERDATA_RESPONSE_STRING,
	SERVERDATA_RESPONSE_REMOTEBUG,
};

//-----------------------------------------------------------------------------
// Purpose: interface for the dedicated server UI to access the game server data
//			designed to be a simple data parsing interface so that the implementation
//			can be as similar to remote administration as possible
//-----------------------------------------------------------------------------
class IGameServerData
{
public:
	IGameServerData( const IGameServerData & ) = delete;
	IGameServerData &operator=( const IGameServerData & ) = delete;
	IGameServerData();

	// handles a request
	void WriteDataRequest( ra_listener_id listener, const void *buffer, int bufferSize );
	void WriteDataRequest( CRConServer *pNetworkListener, ra_listener_id listener, const void *buffer, int bufferSize);

	// gets return value from the server
	// returns the number of bytes read
	int ReadDataResponse( ra_listener_id listener, void *buffer, int bufferSize);
	int GetDataResponseSize( ra_listener_id listener );

	// sends a message to all the watching admin UI's
	void SendMessageToAdminUI( ra_listener_id listenerID, const char *message);

	void SendVProfData( ra_listener_id listenerID, bool bGroupData, void *data, int len );

	ra_listener_id GetNextListenerID( bool authConnection = true, const netadr_t *adr = nullptr );
	void RegisterAdminUIID( ra_listener_id listener ) { m_AdminUIID = listener; }

	ra_listener_id GetAdminUIID() { return m_AdminUIID; }
	void GetStatsString(char *buf, int bufSize); // also used by the 'stats' command

	void UploadScreenshot( const char *pFileName );

	void RemoteBug( const char *pBugPath );

public:
	void RespondString( ra_listener_id listener, int requestID, const char *pString );
	void RequestValue( ra_listener_id listener, int requestID, const char *variable );
	void SetValue(const char *variable, const char *value);
	void ExecCommand(const char *cmdString);
	bool LookupValue(const char *variable, ks::text_writer &value);
	const char *LookupStringValue(const char *variable);
	bool IsAuthenticated( ra_listener_id listener );
	void CheckPassword( CRConServer *pNetworkListener, ra_listener_id listener, int requestID, const char *password );
	void BadPassword( CRConServer *pNetworkListener, ra_listener_id listener );
	void LogCommand(  ra_listener_id listener, const char *msg );
	void SendResponseToClient( ra_listener_id listenerID, ServerDataResponseType_t type, void *pData, int nDataLen );

	// specific value requests
	void GetUserBanList(ks::text_writer &value);
	void GetPlayerList(ks::text_writer &value);
	void GetMapList(ks::text_writer &value);

	// list of responses waiting to be sent
	struct DataResponse_t
	{
		ks::byte_writer packet;
		ra_listener_id responderID;
	};
	std::list<DataResponse_t> m_ResponsePackets;

	struct ListenerStore_t
	{
		ra_listener_id	listenerID;
		bool			authenticated;
		bool			m_bHasAddress;
		netadr_t		adr;
	};
	
	std::vector<ListenerStore_t>	m_ListenerIDs;
	ra_listener_id				m_NextListenerID;

	int m_nScreenshotListener;
	int m_nBugListener;
	int m_iBytesSent;
	int m_iBytesReceived;
	ra_listener_id				m_AdminUIID;
};

/* PACKET FORMAT

REQUEST:
  int requestID;
  int ServerDataRequestType_t;
  NullTerminatedString (variable or command)
  NullTerminatedString (value)

RESPONSE:
  int requestID;
  int ServerDataResponseType_t;
  NullTerminatedString (variable)
  NullTerminatedString (value)

*/

inline constexpr const char *GAMESERVERDATA_INTERFACE_VERSION = "GameServerData001";
