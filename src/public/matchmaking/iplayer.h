#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

import std;
import ks.core.platform;
import ks.core.types;
import ks.platform;
struct TitleDataFieldsDescription_t;

struct UserProfileData
{
	float	reputation;
	int32	difficulty;
	int32	sensitivity;
	int32	yaxis;
	int32	vibration;
	int32	color1, color2;
	int32	action_autoaim;
	int32	action_autocenter;
	int32	action_movementcontrol;
	int32	region;
	int32	achearned;
	int32	cred;
	int32	zone;
	int32	titlesplayed;
	int32	titleachearned;
	int32	titlecred;
};

//Players are a wrapper or a networked player, as such they may not have all the information current, particularly when first created.
class IPlayer
{
public:
	enum OnlineState_t
	{
		STATE_OFFLINE,
		STATE_NO_MULTIPLAYER,
		STATE_ONLINE,
	};

public:
	//Info
	XUID GetXUID() { return 0; }
	int GetPlayerIndex() { return -1; }

	char const * GetName() { return ""; }

	OnlineState_t GetOnlineState() { return STATE_OFFLINE; }
};

struct MatchmakingData;
class IPlayerRankingDataStore; 

class IPlayerLocal : public IPlayer
{
public:
	const UserProfileData& GetPlayerProfileData() { static const UserProfileData s_empty{}; return s_empty; }

	MatchmakingData * GetPlayerMatchmakingData( void ) { return nullptr; }
	void UpdatePlayerMatchmakingData( int mmDataType ) {}
	void ResetPlayerMatchmakingData( int mmDataScope ) {}

	const void * GetPlayerTitleData( int iTitleDataIndex ) { return nullptr; }
	void UpdatePlayerTitleData( TitleDataFieldsDescription_t const *fdKey, const void *pvNewTitleData, int numNewBytes ) {}

	void SetNeedsSave( void ) {}

	bool IsTitleDataStorageConnected( void ) { return false; }
};
