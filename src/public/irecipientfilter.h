#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;

//-----------------------------------------------------------------------------
// Purpose: Routes a message to users. One concrete type: the recipient list and the two flags;
// the engine's and each game side's filters (CRecipientFilter & co.) derive to fill it in.
//-----------------------------------------------------------------------------
class IRecipientFilter
{
public:
	bool	IsReliable( void ) const { return m_bReliable; }
	bool	IsInitMessage( void ) const { return m_bInitMessage; }

	int		GetRecipientCount( void ) const { return static_cast< int >( m_Recipients.size() ); }
	int		GetRecipientIndex( int slot ) const
	{
		if ( slot < 0 || slot >= GetRecipientCount() )
			return -1;
		return m_Recipients[ slot ];
	}

protected:
	bool				m_bReliable = false;
	bool				m_bInitMessage = false;
	std::vector< int >	m_Recipients;
};
