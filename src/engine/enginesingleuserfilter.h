#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
#include "irecipientfilter.h"
import std;
#include "const.h"

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CEngineRecipientFilter : public IRecipientFilter
{
public:	// IRecipientFilter interface:
	
					CEngineRecipientFilter();

public:

	void			Reset( void );

	void			MakeInitMessage( void );
	void			MakeReliable( void );

	void			AddAllPlayers( void );
	void			AddRecipientsByPVS( const Vector& origin );
	void			AddRecipientsByPAS( const Vector& origin );
	void			AddPlayersFromBitMask( CPlayerBitVec& playerbits );
	void			AddPlayersFromFilter( const IRecipientFilter *filter );
	void			AddRecipient( int playerindex );
	void			RemoveRecipient( int playerindex );
	bool			IncludesPlayer(int playerindex);
	
};

//-----------------------------------------------------------------------------
// Purpose: Simple filter for doing MSG_ONE type stuff directly in engine
//-----------------------------------------------------------------------------
class CEngineSingleUserFilter : public IRecipientFilter
{
public:
	CEngineSingleUserFilter( int clientindex, bool bReliable = false )
	{
		m_bReliable = bReliable;
		m_Recipients.push_back( clientindex );
	}
};
