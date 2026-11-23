#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include "snd_audio_source.h"
#include "snd_wave_mixer.h"
#include "sound_private.h"
#include "snd_wave_source.h"
import ks.core.basetypes;
import ks.core.types;

class IWaveData;

class CAudioMixerWave : public CAudioMixer
{
public:
							CAudioMixerWave( std::uint16_t kind, IWaveData *data );
							~CAudioMixerWave( void );

	int						MixDataToDevice_Impl( channel_t *pChannel, int sampleCount, int outputRate, int outputOffset );
	int						SkipSamples_Impl( channel_t *pChannel, int sampleCount, int outputRate, int outputOffset );
	bool					ShouldContinueMixing_Impl( void );

	// The two functions of the wave mixers that differ by kind: they dispatch on the kind to the
	// M_Impl of the mixer's class (snd_wave_mixer.cpp).
	void					Mix_Impl( channel_t *pChannel, void *pData, int outputOffset, int inputOffset, fixedint fracRate, int outCount, int timecompress ) = delete;
	int						GetOutputData_Impl( void **pData, int sampleCount, char copyBuf[AUDIOSOURCE_COPYBUF_SIZE] ) = delete;
	void					Mix( channel_t *pChannel, void *pData, int outputOffset, int inputOffset, fixedint fracRate, int outCount, int timecompress );
	int						GetOutputData( void **pData, int sampleCount, char copyBuf[AUDIOSOURCE_COPYBUF_SIZE] );

	// the default of GetOutputData: reads straight from the wave data
	int						GetOutputDataFromSource( void **pData, int sampleCount, char copyBuf[AUDIOSOURCE_COPYBUF_SIZE] );

	CAudioSource*			GetSource_Impl( void );
	int						GetSamplePosition_Impl( void );
	float					ModifyPitch_Impl( float pitch );
	float					GetVolumeScale_Impl( void );
	
	// Move the current position to newPosition
	bool					IsSetSampleStartSupported_Impl() const;
	void					SetSampleStart_Impl( int newPosition );
	
	// End playback at newEndPosition
	void					SetSampleEnd_Impl( int newEndPosition );

	void					SetStartupDelaySamples_Impl( int delaySamples );
	
	// private helper routines

	char *					LoadMixBuffer( channel_t *pChannel, int sample_load_request, int *psamples_loaded, char copyBuf[AUDIOSOURCE_COPYBUF_SIZE] );
	int						MixDataToDevice_( channel_t *pChannel, int sampleCount, int outputRate, int outputOffset, bool bSkipAllSamples );
	int						GetSampleLoadRequest( double rate, int sampleCount, bool bInterpolated_pitch );

	bool					IsReadyToMix_Impl();
	int						GetPositionForSave_Impl() { return Mixer().GetSamplePosition(); }
	void					SetPositionFromSaved_Impl( int savedPosition ) { Mixer().SetSampleStart(savedPosition); }

protected:
	// the mixer as the interface sees it: calls through it reach the member of the mixer's own class
	CAudioMixer				&Mixer() { return *this; }
	const CAudioMixer		&Mixer() const { return *this; }

	double				m_fsample_index;			// index of next sample to output
	int64				m_sample_max_loaded;		// count of total samples loaded - ie: the index of 
													// the next sample to be loaded.
	int64				m_sample_loaded_index;		// index of last sample loaded

	IWaveData			*m_pData;
	double 				m_forcedEndSample;
	bool				m_finished;
	int					m_delaySamples;
};

// 8/16 bit mono/stereo PCM: maps mixing to the device's mixer of that format
class CAudioMixerWavePCM : public CAudioMixerWave
{
public:
	CAudioMixerWavePCM( IWaveData *data, int channels, int bits );
	int GetMixSampleSize_Impl() { return CalcSampleSize( m_nBits, m_nChannels ); }
	void Mix_Impl( channel_t *pChannel, void *pData, int outputOffset, int inputOffset, fixedint fracRate, int outCount, int timecompress );
	int GetOutputData_Impl( void **pData, int sampleCount, char copyBuf[AUDIOSOURCE_COPYBUF_SIZE] ) { return GetOutputDataFromSource( pData, sampleCount, copyBuf ); }

private:
	int m_nChannels;		// 1 or 2
	int m_nBits;			// 8 or 16
};
