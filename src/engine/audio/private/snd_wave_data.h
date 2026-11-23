#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include "snd_audio_source.h"
import std;
import ks.core.basetypes;
import ks.core.types;

//-----------------------------------------------------------------------------
// Purpose: Linear iterator over source data.
//			Keeps track of position in source, and maintains necessary buffers
//-----------------------------------------------------------------------------
class IWaveData
{
public:
	// The wave data are a closed set (WaveDataKinds in snd_wave_data.cpp: streamed, in memory, voice):
	// every call below dispatches on the kind to the M_Impl of its class.

	// Destroys wave data of any kind
	static void					Delete( IWaveData *pData );

	CAudioSource				&Source( void );
	int							ReadSourceData( void **pData, int64 sampleIndex, int sampleCount, char copyBuf[AUDIOSOURCE_COPYBUF_SIZE] );
	bool						IsReadyToMix();
	void						UpdateLoopPosition( int nLoopPosition );

	CAudioSource				&Source_Impl( void ) = delete;
	int							ReadSourceData_Impl( void **pData, int64 sampleIndex, int sampleCount, char copyBuf[AUDIOSOURCE_COPYBUF_SIZE] ) = delete;
	bool						IsReadyToMix_Impl() = delete;
	void						UpdateLoopPosition_Impl( int nLoopPosition ) = delete;

protected:
	explicit IWaveData( std::uint16_t kind ) : m_Kind( kind ) {}
	~IWaveData( void ) {}

	std::uint16_t				m_Kind;
};

class CAudioSourceWave;

// The data of a voice channel is whatever the voice source gets from the voice code
class CWaveDataVoice : public IWaveData
{
public:
	explicit CWaveDataVoice( CAudioSourceWave &source );	// snd_wave_data.cpp

	CAudioSource &Source_Impl( void );
	// this file is in memory, simply pass along the data request to the source
	int ReadSourceData_Impl( void **pData, int64 sampleIndex, int sampleCount, char copyBuf[AUDIOSOURCE_COPYBUF_SIZE] );
	bool IsReadyToMix_Impl() { return true; }
	void UpdateLoopPosition_Impl( int nLoopPosition );

private:
	CAudioSourceWave		&m_source;	// pointer to source
};

class IFileReadBinary;
class CSfxTable;

extern IWaveData *CreateWaveDataStream( CAudioSource &source, CAudioSource *pStreamSource, const char *pFileName, int dataStart, int dataSize, CSfxTable *pSfx, int startOffset, int skipInitialSamples, SoundError &soundError );
extern IWaveData *CreateWaveDataMemory( CAudioSource &source );

void PrefetchDataStream( const char *pFileName, int dataOffset, int dataSize );
