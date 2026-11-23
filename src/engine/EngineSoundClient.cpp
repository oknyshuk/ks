// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.dbg;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.createinterface;
import ks.tier1.strtools;
#include "engine/IEngineSound.h"
import std;
#include "sound.h"
#include "client.h"
#include "vox.h"
#include "icliententity.h"
#include "icliententitylist.h"
#include "enginesingleuserfilter.h"
#include "snd_audio_source.h"
#include "audio/private/snd_sfx.h"
#include "cl_demo.h"

// HACK:  expose in sound.h maybe?
void DSP_FastReset(int dsp);

extern float g_flReplaySoundFade;

#include "enginesoundimpl.h"


//-----------------------------------------------------------------------------
// Client-server neutral sound interface accessor
//-----------------------------------------------------------------------------
static IEngineSound s_EngineSoundClient{ IEngineSound::kind_t::client };
#include "engine_entry.h"
IEngineSound &ks::eng::sound_client() { return s_EngineSoundClient; }

extern void dsp_player_set( int val );

static bool s_bMoviePlaying = false;

IEngineSound *EngineSoundClient()
{
	return &s_EngineSoundClient;
}




//-----------------------------------------------------------------------------
// Precache a particular sample
//-----------------------------------------------------------------------------
bool sound_cl::PrecacheSound( const char *pSample, bool bPreload, bool bIsUISound )
{
	CSfxTable *pTable = S_PrecacheSound( pSample );
	if ( pTable )
	{
		if ( bIsUISound )
		{
			S_MarkUISound( pTable );
		}
		return true;
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pSample - 
//-----------------------------------------------------------------------------
void sound_cl::PrefetchSound( const char *pSample )
{
	S_PrefetchSound( pSample, true );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pSample - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool sound_cl::IsSoundPrecached( const char *pSample )
{
	if ( pSample && TestSoundChar(pSample, CHAR_SENTENCE) )
	{
		return true;
	}

	int idx = GetBaseLocalClient().LookupSoundIndex( pSample );
	if ( idx == -1 )
		return false;
	return true;
}

//-----------------------------------------------------------------------------
// Returns if the sound is looping
//-----------------------------------------------------------------------------
bool sound_cl::IsLoopingSound( const char *pSample )
{
	CSfxTable *pTable = S_PrecacheSound( pSample );
	if ( !pTable || !pTable->pSource )
		return false;

	return pTable->pSource->IsLooped();
}

extern IBaseClientDLL *g_ClientDLL;

//-----------------------------------------------------------------------------
// Actually does the work of emitting a sound
//-----------------------------------------------------------------------------
int sound_cl::EmitSoundInternal( IRecipientFilter& filter, int iEntIndex, int iChannel, const char *pSoundEntry, HSOUNDSCRIPTHASH nSoundEntryHash, const char *pSample, 
	float flVolume, soundlevel_t iSoundLevel, int nSeed, int iFlags, int iPitch, 
	const Vector *pOrigin, const Vector *pDirection, std::vector< Vector >* pUtlVecOrigins, bool bUpdatePositions, float soundtime /*= 0.0f*/, int speakerentity /*= -1*/ )
{
	;

	if (flVolume < 0 || flVolume > 1)
	{
		Warning ("EmitSound: %s volume out of bounds = %f\n", pSample, flVolume);
		return 0;
	}

	if (iSoundLevel < MIN_SNDLVL_VALUE || iSoundLevel > MAX_SNDLVL_VALUE)
	{
		Warning ("EmitSound: %s soundlevel out of bounds = %d\n", pSample, iSoundLevel);
		return 0;
	}

	if (iPitch < 0 || iPitch > 255)
	{
		Warning ("EmitSound: %s pitch out of bounds = %i\n", pSample, iPitch);
		return 0;
	}

	bool bInEyeSound = false;

	if (iEntIndex < 0)
	{
		bInEyeSound = true;
		if (g_ClientDLL)
			iEntIndex = g_ClientDLL->GetInEyeEntity();

		if (iEntIndex < 0)
			iEntIndex = GetLocalClient().GetViewEntity();
	}

	// See if local player is a recipient
	int i = 0;
	int c = filter.GetRecipientCount();
	for ( ; i < c ; i++ )
	{
		int index = filter.GetRecipientIndex( i );
		if ( index == GetLocalClient().m_nPlayerSlot + 1 )
			break;
	}

	// Local player not receiving sound
	if ( i >= c )
		return 0;


	// Point at origin if they didn't specify a sound source.
	Vector vecDummyOrigin;
	if (!pOrigin)
	{
		// Try to use the origin of the entity
		IClientEntity *pEnt = entitylist->GetClientEntity( iEntIndex );
		// don't update position if we stop this sound
		if (pEnt && !(iFlags & SND_STOP) )
		{
			vecDummyOrigin = pEnt->GetRenderOrigin();
		}
		else
		{
			vecDummyOrigin.Init();
		}

		pOrigin = &vecDummyOrigin;
	}

	Vector vecDirection;
	if (!pDirection)
	{
		IClientEntity *pEnt = entitylist->GetClientEntity( iEntIndex );
		if (pEnt && !(iFlags & SND_STOP))
		{
			QAngle angles;
			angles = pEnt->GetAbsAngles();
			AngleVectors( angles, &vecDirection );
		}
		else
		{
			vecDirection.Init();
		}

		pDirection = &vecDirection;
	}

	if ( pUtlVecOrigins )
	{
		(*pUtlVecOrigins).push_back( *pOrigin );
	}

	// L4D
	float delay = soundtime;
	if ( soundtime > 0.0f )
	{
		// this sound was played directly on the client, use its clock sync
		delay = S_ComputeDelayForSoundtime( soundtime, CLOCK_SYNC_CLIENT );
		if ( delay < 0 && delay > -0.100f )
		{
			delay = 0;
		}
	}

	StartSoundParams_t params;
	params.staticsound = iChannel == CHAN_STATIC;
	params.soundsource = iEntIndex;
	params.entchannel = iChannel;
	params.origin = *pOrigin;
	params.direction = *pDirection;
	params.bUpdatePositions = bUpdatePositions;
	params.fvol = flVolume;
	params.soundlevel = iSoundLevel;
	params.flags = iFlags;
	params.pitch = iPitch;
	params.fromserver = false;
	params.delay = delay;
	params.speakerentity = speakerentity;
	params.m_bIsScriptHandle = ( iFlags & SND_IS_SCRIPTHANDLE ) ? true : false ;
	params.m_bInEyeSound = bInEyeSound;
	if ( iFlags & SND_GENERATE_GUID )
	{
		params.m_nQueuedGUID = StartSoundParams_t::GENERATE_GUID;
	}

	// soundentry handling
	if ( iFlags & SND_IS_SCRIPTHANDLE )
	{
		// Don't actually play sounds if playing a demo and skipping ahead
		// but always stop sounds
		if ( demoplayer->IsSkipping() && !(iFlags&SND_STOP) )
		{
			return 0;
		}
		params.m_nSoundScriptHash = nSoundEntryHash;
		return S_StartSoundEntry( params, nSeed, false );
	}

	CSfxTable *pSound = S_PrecacheSound(pSample);
	if (!pSound)
		return 0;

	params.pSfx = pSound;

	// Don't actually play sounds if playing a demo and skipping ahead
	// but always stop sounds
	if ( demoplayer->IsSkipping() && !(iFlags&SND_STOP) )
	{
		return 0;
	}
	return S_StartSound( params );
}


//-----------------------------------------------------------------------------
// Plays a sentence
//-----------------------------------------------------------------------------
void sound_cl::EmitSentenceByIndex( IRecipientFilter& filter, int iEntIndex, int iChannel, 
	int iSentenceIndex, float flVolume, soundlevel_t iSoundLevel, int nSeed, int iFlags, int iPitch,
	const Vector *pOrigin, const Vector *pDirection, std::vector< Vector >* pUtlVecOrigins, bool bUpdatePosition, float soundtime /*= 0.0f*/, int speakerentity /*= -1*/ )
{
	if ( iSentenceIndex >= 0 )
	{
		char pName[8];
		V_snprintf( pName, sizeof(pName), "!%d", iSentenceIndex );
		EmitSoundInternal( filter, iEntIndex, iChannel, nullptr, SOUNDEMITTER_INVALID_HASH, pName, flVolume, iSoundLevel, nSeed,
			iFlags, iPitch, pOrigin, pDirection, pUtlVecOrigins, bUpdatePosition, soundtime, speakerentity );
	}
}


//-----------------------------------------------------------------------------
// Emits a sound
//-----------------------------------------------------------------------------
int sound_cl::EmitSound( IRecipientFilter& filter, int iEntIndex, int iChannel, const char *pSoundEntry, HSOUNDSCRIPTHASH nSoundEntryHash, const char *pSample, 
	float flVolume, float flAttenuation, int nSeed, int iFlags, int iPitch, 
	const Vector *pOrigin, const Vector *pDirection, std::vector< Vector >* pUtlVecOrigins, bool bUpdatePositions, float soundtime /*= 0.0f*/, int speakerentity /*= -1*/ )
{
	CVProfScope _( "CEngineSoundClient::EmitSound", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );
	return EmitSound( filter, iEntIndex, iChannel, pSoundEntry, nSoundEntryHash, pSample, flVolume, ATTN_TO_SNDLVL( flAttenuation ), nSeed, iFlags, 
		iPitch, pOrigin, pDirection, pUtlVecOrigins, bUpdatePositions, soundtime, speakerentity );

}


int sound_cl::EmitSound( IRecipientFilter& filter, int iEntIndex, int iChannel, const char *pSoundEntry, HSOUNDSCRIPTHASH nSoundEntryHash, const char *pSample, 
	float flVolume, soundlevel_t iSoundLevel, int nSeed, int iFlags, int iPitch, 
	const Vector *pOrigin, const Vector *pDirection, std::vector< Vector >* pUtlVecOrigins, bool bUpdatePositions, float soundtime /*= 0.0f*/, int speakerentity /*= -1*/ )
{
	CVProfScope _( "CEngineSoundClient::EmitSound", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );
	if ( pSample && TestSoundChar(pSample, CHAR_SENTENCE) )
	{
		int iSentenceIndex = -1;
		VOX_LookupString( PSkipSoundChars(pSample), &iSentenceIndex );
		if (iSentenceIndex >= 0)
		{
			EmitSentenceByIndex( filter, iEntIndex, iChannel, iSentenceIndex, flVolume,
				iSoundLevel, nSeed, iFlags, iPitch, pOrigin, pDirection, pUtlVecOrigins, bUpdatePositions, soundtime, speakerentity );
		}
		else
		{
			DevWarning( 2, "Unable to find %s in sentences.txt\n", PSkipSoundChars(pSample));
		}
		return -1;
	}
	else
	{
		return EmitSoundInternal( filter, iEntIndex, iChannel, pSoundEntry, nSoundEntryHash, pSample, flVolume, iSoundLevel, nSeed,
			iFlags, iPitch, pOrigin, pDirection, pUtlVecOrigins, bUpdatePositions, soundtime, speakerentity );
	}
}

//-----------------------------------------------------------------------------
// Stops a sound
//-----------------------------------------------------------------------------
void sound_cl::StopSound( int iEntIndex, int iChannel, const char *pSample, HSOUNDSCRIPTHASH nSoundEntryHash )
{
	;

	CEngineSingleUserFilter filter( GetLocalClient().m_nPlayerSlot + 1 );
	EmitSound( filter, iEntIndex, iChannel, pSample, nSoundEntryHash, pSample, 0, SNDLVL_NONE, 0, SND_STOP, PITCH_NORM,
		nullptr, nullptr, nullptr, true );
}


void sound_cl::SetRoomType( IRecipientFilter& filter, int roomType )
{
}

void sound_cl::SetPlayerDSP( IRecipientFilter& filter, int dspType, bool fastReset )
{
	dsp_player_set( dspType );
	if ( fastReset )
	{
		DSP_FastReset( dspType );
	}
}


int sound_cl::EmitAmbientSound( const char *pSample, float flVolume, 
										  int iPitch, int flags, float soundtime /*= 0.0f*/ )
{
	float delay = 0.0f;
	if ( soundtime != 0.0f )
	{
		delay = soundtime - GetBaseLocalClient().m_flLastServerTickTime;
	}

	CSfxTable *pSound = S_PrecacheSound(pSample);

	StartSoundParams_t params;
	params.staticsound = true;
	params.soundsource = SOUND_FROM_LOCAL_PLAYER;
	params.entchannel = CHAN_STATIC;
	params.pSfx = pSound;
	params.origin = vec3_origin;
	params.fvol = flVolume;
	params.soundlevel = SNDLVL_NONE;
	params.flags = flags;
	params.pitch = iPitch;
	params.fromserver = false;
	params.delay = delay;

	return S_StartSound( params );
}

void sound_cl::StopAllSounds(bool bClearBuffers)
{
	S_StopAllSounds( bClearBuffers );
}

bool sound_cl::GetPreventSound( void )
{
	return S_GetPreventSound( );
}

float sound_cl::GetDistGainFromSoundLevel( soundlevel_t soundlevel, float dist )
{
	return S_GetGainFromSoundLevel( soundlevel, dist );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pSample - 
// Output : float
//-----------------------------------------------------------------------------
float sound_cl::GetSoundDuration( const char *pSample )
{
	return AudioSource_GetSoundDuration( pSample );
}

// Client .dll only functions
//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
// Output : int	
//-----------------------------------------------------------------------------
int sound_cl::GetGuidForLastSoundEmitted()
{
	return S_GetGuidForLastSoundEmitted();
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : guid - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool sound_cl::IsSoundStillPlaying( int guid )
{
	return S_IsSoundStillPlaying( guid );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : guid - 
//-----------------------------------------------------------------------------
void sound_cl::StopSoundByGuid( int guid, bool bForceSync )
{
	S_StopSoundByGuid( guid, bForceSync );
}

//-----------------------------------------------------------------------------
// Purpose: Retrieves list of all active sounds
// Input  : sndlist - 
//-----------------------------------------------------------------------------
void sound_cl::GetActiveSounds( std::vector< SndInfo_t >& sndlist )
{
	S_GetActiveSounds( sndlist );
}

//-----------------------------------------------------------------------------
// Purpose: Set's master volume (0.0->1.0)
// Input  : guid - 
//			fvol - 
//-----------------------------------------------------------------------------
void sound_cl::SetVolumeByGuid( int guid, float fvol )
{
	S_SetVolumeByGuid( guid, fvol );
}

//-----------------------------------------------------------------------------
// Purpose: Returns sound's current elapsed time
// Input  : guid - 
//-----------------------------------------------------------------------------
float sound_cl::GetElapsedTimeByGuid( int guid )
{
	return S_GetElapsedTimeByGuid( guid );
}


//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void sound_cl::PrecacheSentenceGroup( const char *pGroupName )
{
	VOX_PrecacheSentenceGroup( EngineSoundClient(), pGroupName );
}

void sound_cl::NotifyBeginMoviePlayback()
{
	StopAllSounds(true);

	s_bMoviePlaying = true;
}

void sound_cl::NotifyEndMoviePlayback()
{

	s_bMoviePlaying = false;
}

bool sound_cl::IsMoviePlaying()
{
	return s_bMoviePlaying;
}

bool sound_cl::GetSoundChannelVolume( const char* sound, float &flVolumeLeft, float &flVolumeRight )
{
	return S_GetSoundChannelVolume( sound, flVolumeLeft, flVolumeRight );
}

void sound_cl::SetReplaySoundFade( float flReplayVolume )
{
	g_flReplaySoundFade = flReplayVolume;
}

float sound_cl::GetReplaySoundFade()
{
	return g_flReplaySoundFade;
}
