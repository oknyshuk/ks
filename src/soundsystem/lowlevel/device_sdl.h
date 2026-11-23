// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

#pragma once

#include <SDL3/SDL.h>
import ks.core.platform;
import ks.core.wchartypes;
import ks.platform;
import std;
#include "soundsystem/lowlevel.h"

// The SDL audio output device (device_sdl.cpp).
class CAudioSDL : public IAudioDevice2
{
public:
	CAudioSDL();

	~CAudioSDL();

	bool		Init( const audio_device_init_params_t &params );
	void		OutputBuffer_Impl( int nChannels, CAudioMixBuffer *pChannelArray );
	void		Shutdown_Impl();
	int			QueuedBufferCount_Impl();
	int			EmptyBufferCount_Impl();
	void		CancelOutput_Impl();
	void		WaitForComplete_Impl();
	void		UpdateFocus_Impl( bool bWindowHasFocus );
	void		ClearBuffer_Impl();
	const wchar_t *GetDeviceID_Impl() const;
	void		OutputDebugInfo_Impl() const;

	bool		SetShouldPlayWhenNotInFocus_Impl( bool bPlayEvenWhenNotInFocus )
	{
		m_savedParams.m_bPlayEvenWhenNotInFocus = bPlayEvenWhenNotInFocus;
		return true;
	}

	// inline methods
	inline int BytesPerSample() { return BitsPerSample()>>3; }

	void FillAudioBuffer( SDL_AudioStream *stream, int additional_amount );


private:

	// no copies of this class ever
	CAudioSDL( const CAudioSDL & ); 
	CAudioSDL & operator=( const CAudioSDL & ); 

	int	SamplesPerBuffer() { return MIX_BUFFER_SIZE; }
	int BytesPerBuffer() { return m_nBufferSizeBytes; }

	SDL_AudioStream *m_pStream;

	audio_device_init_params_t m_savedParams;

	int			m_nDeviceIndex;
	uint		m_nBufferSizeBytes;
	uint		m_nBufferCount;
	wchar_t		m_deviceID[256];

	enum { kNumBuffers = 32 };
	short		*m_pBuffer[ kNumBuffers ];
	int m_nReadBuffer, m_nWriteBuffer;
	int m_nPartialRead;
	bool m_bAudioStarted;
	std::recursive_mutex m_mutexBuffer;

	bool m_bSilenced;
	float m_fSilencedVol;
};

