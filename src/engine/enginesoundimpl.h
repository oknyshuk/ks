#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
//

#include "engine/IEngineSound.h"
#include "vox.h"
import ks.core.dbg;
import ks.math.compressed_vector;
import ks.math.vector;

extern float g_flReplaySoundFade;

//-----------------------------------------------------------------------------
//
//
//-----------------------------------------------------------------------------
// Per-side implementations of IEngineSound (EngineSoundServer.cpp / EngineSoundClient.cpp)
namespace sound_sv
{
	bool PrecacheSound( const char *pSample, bool bPreload, bool bIsUISound );
	bool IsSoundPrecached( const char *pSample );
	void PrefetchSound( const char *pSample );
	bool IsLoopingSound( const char *pSample );
	float GetSoundDuration( const char *pSample );
	int EmitSound( IRecipientFilter& filter, int iEntIndex, int iChannel, const char *pSoundEntry, HSOUNDSCRIPTHASH iSoundEntryHash, const char *pSample, 
		float flVolume, float flAttenuation, int nSeed, int iFlags, int iPitch, 
		const Vector *pOrigin, const Vector *pDirection, std::vector< Vector >* pUtlVecOrigins, bool bUpdatePositions, float soundtime = 0.0f, int speakerentity = -1 );
	int EmitSound( IRecipientFilter& filter, int iEntIndex, int iChannel, const char *pSoundEntry, HSOUNDSCRIPTHASH iSoundEntryHash, const char *pSample, 
		float flVolume, soundlevel_t iSoundLevel, int nSeed, int iFlags, int iPitch, 
		const Vector *pOrigin, const Vector *pDirection, std::vector< Vector >* pUtlVecOrigins, bool bUpdatePositions, float soundtime = 0.0f, int speakerentity = -1 );
	void EmitSentenceByIndex( IRecipientFilter& filter, int iEntIndex, int iChannel, int iSentenceIndex, 
		float flVolume, soundlevel_t iSoundLevel, int nSeed, int iFlags, int iPitch,
		const Vector *pOrigin, const Vector *pDirection, std::vector< Vector >* pUtlVecOrigins, bool bUpdatePositions, float soundtime = 0.0f, int speakerentity = -1 );
	void StopSound( int iEntIndex, int iChannel, const char *pSample, HSOUNDSCRIPTHASH nSoundEntryHash = SOUNDEMITTER_INVALID_HASH );
	void StopAllSounds( bool bClearBuffers );
	// Set the room type for a player
	void SetRoomType( IRecipientFilter& filter, int roomType );
	void SetPlayerDSP( IRecipientFilter& filter, int dspType, bool fastReset );
	// emit an "ambient" sound that isn't spatialized - specify left/right volume
	// only available on the client, assert on server
	int EmitAmbientSound( const char *pSample, float flVolume, int iPitch, int flags, float soundtime = 0.0f );
	float GetDistGainFromSoundLevel( soundlevel_t soundlevel, float dist );
	// Client .dll only functions
	int		GetGuidForLastSoundEmitted();
	bool	IsSoundStillPlaying( int guid );
	void	StopSoundByGuid( int guid, bool bForce );
	// Retrieves list of all active sounds
	void	GetActiveSounds( std::vector< SndInfo_t >& sndlist );
	// Set's master volume (0.0->1.0)
	void	SetVolumeByGuid( int guid, float fvol );
	// return's sound's current elapsed time
	float GetElapsedTimeByGuid( int guid);
	void	PrecacheSentenceGroup( const char *pGroupName );
	void	NotifyBeginMoviePlayback();
	void	NotifyEndMoviePlayback();
	bool	IsMoviePlaying();
	bool	GetSoundChannelVolume( const char* sound, float &flVolumeLeft, float &flVolumeRight );
	bool GetPreventSound( );
	void SetReplaySoundFade( float flReplayVolume );
	float GetReplaySoundFade();
	void SetReplayMusicGain( float flReplayMusicGain );
	float GetReplayMusicGain();
	void EmitSoundInternal( IRecipientFilter& filter, int iEntIndex, int iChannel, const char *pSoundEntry, HSOUNDSCRIPTHASH iSoundEntryHash, const char *pSample, 
		float flVolume, soundlevel_t iSoundLevel, int nSeed, int iFlags, int iPitch, 
		const Vector *pOrigin, const Vector *pDirection, std::vector< Vector >* pUtlVecOrigins, bool bUpdatePositions, float soundtime = 0.0f, int speakerentity = -1 );
}

namespace sound_cl
{
	bool PrecacheSound( const char *pSample, bool bPreload, bool bIsUISound );
	bool IsSoundPrecached( const char *pSample );
	void PrefetchSound( const char *pSample );
	bool IsLoopingSound( const char *pSample );
	float GetSoundDuration( const char *pSample );
	int EmitSound( IRecipientFilter& filter, int iEntIndex, int iChannel, const char *pSoundEntry, HSOUNDSCRIPTHASH nSoundEntryHash, const char *pSample, 
		float flVolume, float flAttenuation, int nSeed, int iFlags, int iPitch, 
		const Vector *pOrigin, const Vector *pDirection, std::vector< Vector >* pUtlVecOrigins, bool bUpdatePositions, float soundtime = 0.0f, int speakerentity = -1 );
	int EmitSound( IRecipientFilter& filter, int iEntIndex, int iChannel, const char *pSoundEntry, HSOUNDSCRIPTHASH nSoundEntryHash, const char *pSample, 
		float flVolume, soundlevel_t iSoundLevel, int nSeed, int iFlags, int iPitch, 
		const Vector *pOrigin, const Vector *pDirection, std::vector< Vector >* pUtlVecOrigins, bool bUpdatePositions, float soundtime = 0.0f, int speakerentity = -1 );
	void EmitSentenceByIndex( IRecipientFilter& filter, int iEntIndex, int iChannel, int iSentenceIndex, 
		float flVolume, soundlevel_t iSoundLevel, int nSeed, int iFlags, int iPitch,
		const Vector *pOrigin, const Vector *pDirection, std::vector< Vector >* pUtlVecOrigins, bool bUpdatePositions, float soundtime = 0.0f, int speakerentity = -1 );
	void StopSound( int iEntIndex, int iChannel, const char *pSample, HSOUNDSCRIPTHASH nSoundEntryHash = SOUNDEMITTER_INVALID_HASH );
	void StopAllSounds(bool bClearBuffers);
	void SetRoomType( IRecipientFilter& filter, int roomType );
	void SetPlayerDSP( IRecipientFilter& filter, int dspType, bool fastReset );
	int EmitAmbientSound( const char *pSample, float flVolume, 
		int iPitch, int flags, float soundtime = 0.0f );
	float GetDistGainFromSoundLevel( soundlevel_t soundlevel, float dist );
	// Client .dll only functions
	int		GetGuidForLastSoundEmitted();
	bool	IsSoundStillPlaying( int guid );
	bool	GetSoundChannelVolume( const char* sound, float &flVolumeLeft, float &flVolumeRight );
	void	StopSoundByGuid( int guid, bool bForceSync );
	// Set's master volume (0.0->1.0)
	void	SetVolumeByGuid( int guid, float fvol );
	float   GetElapsedTimeByGuid( int guid );
	// Retrieves list of all active sounds
	void	GetActiveSounds( std::vector< SndInfo_t >& sndlist );
	void	PrecacheSentenceGroup( const char *pGroupName );
	void	NotifyBeginMoviePlayback();
	void	NotifyEndMoviePlayback();
	bool	IsMoviePlaying();
	bool    GetPreventSound( void );
	void SetReplaySoundFade( float flReplayVolume );
	float GetReplaySoundFade();
	int EmitSoundInternal( IRecipientFilter& filter, int iEntIndex, int iChannel, const char *pSoundEntry, HSOUNDSCRIPTHASH nSoundEntryHash, const char *pSample, 
		float flVolume, soundlevel_t iSoundLevel, int nSeed, int iFlags, int iPitch, 
		const Vector *pOrigin, const Vector *pDirection, std::vector< Vector >* pUtlVecOrigins, bool bUpdatePositions, float soundtime = 0.0f, int speakerentity = -1 );
}

