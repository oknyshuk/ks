#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;

class IHLTVServer;


// Stateless handle to the game's HLTV director; the server defines the members (extern "C++").
class IHLTVDirector
{
public:
	bool	IsActive( void ); // true if director is active

	void	AddHLTVServer( IHLTVServer *hltv ); // give the director the engine HLTV interface 
	void	RemoveHLTVServer( IHLTVServer *hltv ); // give the director the engine HLTV interface 
	IHLTVServer* GetHLTVServer( int nIndex ); // get current HLTV server interface
	int		GetHLTVServerCount();
	
	int		GetDirectorTick( void );	// get current broadcast tick from director
	int		GetPVSEntity( void ); // get current view entity (PVS), 0 if coords are used
	Vector	GetPVSOrigin( void ); // get current PVS origin
	float	GetDelay( void ); // returns current delay in seconds

	const char**	GetModEvents();
};
