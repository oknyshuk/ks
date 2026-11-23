#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import std;

//-----------------------------------------------------------------------------
// Purpose: Engine interface into client side prediction system
//-----------------------------------------------------------------------------
class IPrediction
{
public:
	;

	[[gnu::weak]] void	Init( void ); 
	[[gnu::weak]] void	Shutdown( void ); 

	// Run prediction
	[[gnu::weak]] void	Update
					( 
						int startframe,				// World update ( un-modded ) most recently received
						bool validframe,			// Is frame data valid
						int incoming_acknowledged,	// Last command acknowledged to have been run by server (un-modded)
						int outgoing_command		// Last command (most recent) sent to server (un-modded)
					); 

	// We are about to get a network update from the server.  We know the update #, so we can pull any
	//  data purely predicted on the client side and transfer it to the new from data state.
	[[gnu::weak]] void	PreEntityPacketReceived( int commands_acknowledged, int current_world_update_packet, int server_ticks_elapsed ); 
	[[gnu::weak]] void	PostEntityPacketReceived( void ); 
	[[gnu::weak]] void	PostNetworkDataReceived( int commands_acknowledged ); 

	[[gnu::weak]] void	OnReceivedUncompressedPacket( void ); 

	// The engine needs to be able to access a few predicted values
	[[gnu::weak]] void	GetViewOrigin( Vector& org ); 
	[[gnu::weak]] void	SetViewOrigin( Vector& org ); 
	[[gnu::weak]] void	GetViewAngles( QAngle& ang ); 
	[[gnu::weak]] void	SetViewAngles( QAngle& ang ); 
	[[gnu::weak]] void	GetLocalViewAngles( QAngle& ang ); 
	[[gnu::weak]] void	SetLocalViewAngles( QAngle& ang ); 
};
inline IPrediction PredictionEntry;

extern IPrediction *g_pClientSidePrediction;

inline constexpr const char *VCLIENT_PREDICTION_INTERFACE_VERSION = "VClientPrediction001";
