// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk
//
// IEngineSound: selects the server / client implementation by kind.

import ks.platform;
#include "engine/IEngineSound.h"
import std;
#include "enginesoundimpl.h"

bool IEngineSound::PrecacheSound( const char *pSample, bool bPreload, bool bIsUISound )
{
	return m_kind == kind_t::server ? sound_sv::PrecacheSound( pSample, bPreload, bIsUISound ) : sound_cl::PrecacheSound( pSample, bPreload, bIsUISound );
}

bool IEngineSound::IsSoundPrecached( const char *pSample )
{
	return m_kind == kind_t::server ? sound_sv::IsSoundPrecached( pSample ) : sound_cl::IsSoundPrecached( pSample );
}

void IEngineSound::PrefetchSound( const char *pSample )
{
	m_kind == kind_t::server ? sound_sv::PrefetchSound( pSample ) : sound_cl::PrefetchSound( pSample );
}

bool IEngineSound::IsLoopingSound( const char *pSample )
{
	return m_kind == kind_t::server ? sound_sv::IsLoopingSound( pSample ) : sound_cl::IsLoopingSound( pSample );
}

float IEngineSound::GetSoundDuration( const char *pSample )
{
	return m_kind == kind_t::server ? sound_sv::GetSoundDuration( pSample ) : sound_cl::GetSoundDuration( pSample );
}

int IEngineSound::EmitSound( IRecipientFilter& filter, int iEntIndex, int iChannel, const char *pSoundEntry, HSOUNDSCRIPTHASH nSoundEntryHash, const char *pSample, float flVolume, float flAttenuation, int nSeed, int iFlags, int iPitch, const Vector *pOrigin, const Vector *pDirection, std::vector< Vector >* pUtlVecOrigins, bool bUpdatePositions, float soundtime, int speakerentity )
{
	return m_kind == kind_t::server ? sound_sv::EmitSound( filter, iEntIndex, iChannel, pSoundEntry, nSoundEntryHash, pSample, flVolume, flAttenuation, nSeed, iFlags, iPitch, pOrigin, pDirection, pUtlVecOrigins, bUpdatePositions, soundtime, speakerentity ) : sound_cl::EmitSound( filter, iEntIndex, iChannel, pSoundEntry, nSoundEntryHash, pSample, flVolume, flAttenuation, nSeed, iFlags, iPitch, pOrigin, pDirection, pUtlVecOrigins, bUpdatePositions, soundtime, speakerentity );
}

int IEngineSound::EmitSound( IRecipientFilter& filter, int iEntIndex, int iChannel, const char *pSoundEntry, HSOUNDSCRIPTHASH nSoundEntryHash, const char *pSample, float flVolume, soundlevel_t iSoundlevel, int nSeed, int iFlags, int iPitch, const Vector *pOrigin, const Vector *pDirection, std::vector< Vector >* pUtlVecOrigins, bool bUpdatePositions, float soundtime, int speakerentity )
{
	return m_kind == kind_t::server ? sound_sv::EmitSound( filter, iEntIndex, iChannel, pSoundEntry, nSoundEntryHash, pSample, flVolume, iSoundlevel, nSeed, iFlags, iPitch, pOrigin, pDirection, pUtlVecOrigins, bUpdatePositions, soundtime, speakerentity ) : sound_cl::EmitSound( filter, iEntIndex, iChannel, pSoundEntry, nSoundEntryHash, pSample, flVolume, iSoundlevel, nSeed, iFlags, iPitch, pOrigin, pDirection, pUtlVecOrigins, bUpdatePositions, soundtime, speakerentity );
}

void IEngineSound::EmitSentenceByIndex( IRecipientFilter& filter, int iEntIndex, int iChannel, int iSentenceIndex, float flVolume, soundlevel_t iSoundlevel, int nSeed, int iFlags, int iPitch, const Vector *pOrigin, const Vector *pDirection, std::vector< Vector >* pUtlVecOrigins, bool bUpdatePositions, float soundtime, int speakerentity )
{
	m_kind == kind_t::server ? sound_sv::EmitSentenceByIndex( filter, iEntIndex, iChannel, iSentenceIndex, flVolume, iSoundlevel, nSeed, iFlags, iPitch, pOrigin, pDirection, pUtlVecOrigins, bUpdatePositions, soundtime, speakerentity ) : sound_cl::EmitSentenceByIndex( filter, iEntIndex, iChannel, iSentenceIndex, flVolume, iSoundlevel, nSeed, iFlags, iPitch, pOrigin, pDirection, pUtlVecOrigins, bUpdatePositions, soundtime, speakerentity );
}

void IEngineSound::StopSound( int iEntIndex, int iChannel, const char *pSample, HSOUNDSCRIPTHASH nSoundEntryHash )
{
	m_kind == kind_t::server ? sound_sv::StopSound( iEntIndex, iChannel, pSample, nSoundEntryHash ) : sound_cl::StopSound( iEntIndex, iChannel, pSample, nSoundEntryHash );
}

void IEngineSound::StopAllSounds( bool bClearBuffers )
{
	m_kind == kind_t::server ? sound_sv::StopAllSounds( bClearBuffers ) : sound_cl::StopAllSounds( bClearBuffers );
}

void IEngineSound::SetRoomType( IRecipientFilter& filter, int roomType )
{
	m_kind == kind_t::server ? sound_sv::SetRoomType( filter, roomType ) : sound_cl::SetRoomType( filter, roomType );
}

void IEngineSound::SetPlayerDSP( IRecipientFilter& filter, int dspType, bool fastReset )
{
	m_kind == kind_t::server ? sound_sv::SetPlayerDSP( filter, dspType, fastReset ) : sound_cl::SetPlayerDSP( filter, dspType, fastReset );
}

int IEngineSound::EmitAmbientSound( const char *pSample, float flVolume, int iPitch, int flags, float soundtime )
{
	return m_kind == kind_t::server ? sound_sv::EmitAmbientSound( pSample, flVolume, iPitch, flags, soundtime ) : sound_cl::EmitAmbientSound( pSample, flVolume, iPitch, flags, soundtime );
}

float IEngineSound::GetDistGainFromSoundLevel( soundlevel_t soundlevel, float dist )
{
	return m_kind == kind_t::server ? sound_sv::GetDistGainFromSoundLevel( soundlevel, dist ) : sound_cl::GetDistGainFromSoundLevel( soundlevel, dist );
}

int IEngineSound::GetGuidForLastSoundEmitted()
{
	return m_kind == kind_t::server ? sound_sv::GetGuidForLastSoundEmitted() : sound_cl::GetGuidForLastSoundEmitted();
}

bool IEngineSound::IsSoundStillPlaying( int guid )
{
	return m_kind == kind_t::server ? sound_sv::IsSoundStillPlaying( guid ) : sound_cl::IsSoundStillPlaying( guid );
}

void IEngineSound::StopSoundByGuid( int guid, bool bForceSync )
{
	m_kind == kind_t::server ? sound_sv::StopSoundByGuid( guid, bForceSync ) : sound_cl::StopSoundByGuid( guid, bForceSync );
}

void IEngineSound::SetVolumeByGuid( int guid, float fvol )
{
	m_kind == kind_t::server ? sound_sv::SetVolumeByGuid( guid, fvol ) : sound_cl::SetVolumeByGuid( guid, fvol );
}

void IEngineSound::GetActiveSounds( std::vector< SndInfo_t >& sndlist )
{
	m_kind == kind_t::server ? sound_sv::GetActiveSounds( sndlist ) : sound_cl::GetActiveSounds( sndlist );
}

void IEngineSound::PrecacheSentenceGroup( const char *pGroupName )
{
	m_kind == kind_t::server ? sound_sv::PrecacheSentenceGroup( pGroupName ) : sound_cl::PrecacheSentenceGroup( pGroupName );
}

void IEngineSound::NotifyBeginMoviePlayback()
{
	m_kind == kind_t::server ? sound_sv::NotifyBeginMoviePlayback() : sound_cl::NotifyBeginMoviePlayback();
}

void IEngineSound::NotifyEndMoviePlayback()
{
	m_kind == kind_t::server ? sound_sv::NotifyEndMoviePlayback() : sound_cl::NotifyEndMoviePlayback();
}

bool IEngineSound::IsMoviePlaying()
{
	return m_kind == kind_t::server ? sound_sv::IsMoviePlaying() : sound_cl::IsMoviePlaying();
}

bool IEngineSound::GetSoundChannelVolume( const char* sound, float &flVolumeLeft, float &flVolumeRight )
{
	return m_kind == kind_t::server ? sound_sv::GetSoundChannelVolume( sound, flVolumeLeft, flVolumeRight ) : sound_cl::GetSoundChannelVolume( sound, flVolumeLeft, flVolumeRight );
}

float IEngineSound::GetElapsedTimeByGuid( int guid )
{
	return m_kind == kind_t::server ? sound_sv::GetElapsedTimeByGuid( guid ) : sound_cl::GetElapsedTimeByGuid( guid );
}

bool IEngineSound::GetPreventSound( void )
{
	return m_kind == kind_t::server ? sound_sv::GetPreventSound() : sound_cl::GetPreventSound();
}

void IEngineSound::SetReplaySoundFade( float flReplayVolume )
{
	m_kind == kind_t::server ? sound_sv::SetReplaySoundFade( flReplayVolume ) : sound_cl::SetReplaySoundFade( flReplayVolume );
}

float IEngineSound::GetReplaySoundFade() const
{
	return m_kind == kind_t::server ? sound_sv::GetReplaySoundFade() : sound_cl::GetReplaySoundFade();
}

