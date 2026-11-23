#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include "snd_audio_source.h"
class IterateRIFF;
#include "sentence.h"
#include "snd_sfx.h"
import ks.core.basetypes;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.tier1.keyvalues;
import ks.tier1.closed_set;

//=============================================================================
// Functions to create audio sources from wave files or from wave data.
//=============================================================================
extern CAudioSource* Audio_CreateMemoryWave( CSfxTable *pSfx, SoundError &soundError );
extern CAudioSource* Audio_CreateStreamedWave( CSfxTable *pSfx, SoundError &soundError );

class CAudioSourceWave : public CAudioSource
{
public:
	CAudioSourceWave( std::uint16_t kind, CSfxTable *pSfx );
	CAudioSourceWave( std::uint16_t kind, CSfxTable *pSfx, CAudioSourceCachedInfo *info );
	~CAudioSourceWave( void );

	int				GetType_Impl( void );
	void			GetCacheData_Impl( CAudioSourceCachedInfo *info );

	void					Setup( const char *pFormat, int formatSize, IterateRIFF &walk );
	int				SampleRate_Impl( void );
	int				SampleSize_Impl( void );
	int				SampleCount_Impl( void );

	int				Format_Impl( void );
	int				DataSize_Impl( void );

	void					*GetHeader( void );
	bool			IsVoiceSource_Impl();
	bool			IsPlayerVoice_Impl() { return false; }

	void			ParseChunk_Impl( IterateRIFF &walk, int chunkName );
	void			ParseSentence( IterateRIFF &walk );

	void					ConvertSamples( char *pData, int sampleCount );
	bool					IsLooped_Impl( void );
	bool					IsStereoWav_Impl( void );
	bool					IsStreaming_Impl( void );
	int						GetCacheStatus_Impl( void );
	int64					ConvertLoopedPosition( int64 samplePosition );
	void					CacheLoad_Impl( void );
	void					CacheUnload_Impl( void );
	int				ZeroCrossingBefore_Impl( int sample );
	int				ZeroCrossingAfter_Impl( int sample );
	void			ReferenceAdd_Impl( CAudioMixer *pMixer );
	void			ReferenceRemove_Impl( CAudioMixer *pMixer );
	bool			CanDelete_Impl( void );
	CSentence		*GetSentence_Impl( void );
	const char				*GetName(char *pBuf, std::size_t bufLen );
	int				GetQuality_Impl( void );

	bool			IsAsyncLoad_Impl();

	void			CheckAudioSourceCache_Impl();

	char const		*GetFileName_Impl( char *pOutBuffer, std::size_t bufLen );

	// 360 uses alternate play once semantics
	void			SetPlayOnce_Impl( bool bIsPlayOnce ) { m_bIsPlayOnce = true ? bIsPlayOnce : false; }
	bool			IsPlayOnce_Impl() { return true ? m_bIsPlayOnce : false; }

	void			SetSentenceWord_Impl( bool bIsWord ) { m_bIsSentenceWord = bIsWord; }
	bool			IsSentenceWord_Impl() { return m_bIsSentenceWord; }

	int						GetLoopingInfo_Impl( int *pLoopBlock, int *pNumLeadingSamples, int *pNumTrailingSamples );

	int				SampleToStreamPosition_Impl( int samplePosition ) { return 0; }
	int				StreamToSamplePosition_Impl( int streamPosition ) { return 0; }

	// TERROR: limit data read while rebuilding cache
	void					SetRebuildingCache( void ) { m_bIsRebuildingCache = true; }

protected:
	// the source as the interface sees it: calls through it reach the member of the source's own class
	CAudioSource			&Source() { return *this; }

	// calls the ParseChunk of the source's class
	void					ParseChunk( IterateRIFF &walk, int chunkName );	// dispatches to ParseChunk_Impl

	void					ParseCueChunk( IterateRIFF &walk );
	void					ParseSamplerChunk( IterateRIFF &walk );

	void					Init( const char *pHeaderBuffer, int headerSize );
	bool					GetStartupData( int &nFileSize );
	bool					GetXboxAudioStartupData();

	//-----------------------------------------------------------------------------
	// Purpose: 
	// Output : byte
	//-----------------------------------------------------------------------------
	inline byte *GetCachedDataPointer()
	{
		CVProfScope _( "CAudioSourceWave::GetCachedDataPointer", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

		CAudioSourceCachedInfo *info = m_AudioCacheHandle.Get( CAudioSource::AUDIO_SOURCE_WAV, m_pSfx->IsPrecachedSound(), m_pSfx, &m_nCachedDataSize );
		if ( !info )
		{
			contract_assert( !"CAudioSourceWave::GetCachedDataPointer info == NULL" );
			return nullptr;
		}

		return (byte *)info->CachedData();
	}

	int				m_bits;
	int				m_rate;
	int				m_channels;
	int				m_format;
	int				m_sampleSize;
	int				m_loopStart;
	int				m_sampleCount;			// can be "samples" or "bytes", depends on format

	CSfxTable		*m_pSfx;
	CSentence		*m_pTempSentence;

	int				m_dataStart;			// offset of sample data
	int				m_dataSize;				// size of sample data

	char			*m_pHeader;
	int				m_nHeaderSize;

	CAudioSourceCachedInfoHandle_t m_AudioCacheHandle;

	int				m_nCachedDataSize;

	// number of actual samples (regardless of format)
	// compressed formats alter definition of m_sampleCount 
	// used to spare expensive calcs by decoders
	int				m_numDecodedSamples;

	// additional data needed by xma decoder to for looping
	unsigned short	m_loopBlock;			// the block the loop occurs in
	unsigned short	m_numLeadingSamples;	// number of leader samples in the loop block to discard
	unsigned short	m_numTrailingSamples;	// number of trailing samples in the final block to discard
	unsigned short	m_quality;

	unsigned int	m_bNoSentence : 1;
	unsigned int	m_bIsPlayOnce : 1;
	unsigned int	m_bIsSentenceWord : 1;
	unsigned int	m_bIsRebuildingCache : 1;	// TERROR: limit data read while rebuilding cache

private:
	CAudioSourceWave( const CAudioSourceWave & ); // not implemented, not allowed
	int				m_refCount;
	
#ifdef _DEBUG
	// Only set in debug mode so you can see the name.
	const char		*m_pDebugName;
#endif
};

// CAudioSourceMemWave is a bunch of wave data that is all in memory.
// To use it:
// - derive from CAudioSourceMemWave
// - call CAudioSourceWave::Init with a WAVEFORMATEX
// - set m_sampleCount.
// - implement GetDataPointer
class CAudioSourceMemWave : public CAudioSourceWave
{
public:
							CAudioSourceMemWave();
							CAudioSourceMemWave( CSfxTable *pSfx );
							CAudioSourceMemWave( CSfxTable *pSfx, CAudioSourceCachedInfo *info );
	~CAudioSourceMemWave();

	// These are all implemented by CAudioSourceMemWave.
	CAudioMixer*	CreateMixer_Impl( int initialStreamPosition, int skipInitialSamples, bool bUpdateDelayForChoreo, SoundError &soundError );
	int				GetOutputData_Impl( void **pData, int64 samplePosition, int sampleCount, char copyBuf[AUDIOSOURCE_COPYBUF_SIZE] );
	int				ZeroCrossingBefore_Impl( int sample );
	int				ZeroCrossingAfter_Impl( int sample );

	int				GetCacheStatus_Impl( void );
	void			CacheLoad_Impl( void );
	void			CacheUnload_Impl( void );

	// by definition, should already be in memory
	void			Prefetch_Impl() {}

	void			ParseChunk_Impl( IterateRIFF &walk, int chunkName );
	void					ParseDataChunk( IterateRIFF &walk );

protected:								   

	// Whoeover derives must implement this.
	char			*GetDataPointer( void );

	WaveCacheHandle_t		m_hCache;
	StreamHandle_t			m_hStream;

private:
	CAudioSourceMemWave( const CAudioSourceMemWave & ); // not implemented, not accessible
};



//-----------------------------------------------------------------------------
// Purpose: Wave source for streaming wave files
// UNDONE: Handle looping
//-----------------------------------------------------------------------------
class CAudioSourceStreamWave : public CAudioSourceWave
{
public:
	CAudioSourceStreamWave( CSfxTable *pSfx );
	CAudioSourceStreamWave( CSfxTable *pSfx, CAudioSourceCachedInfo *info );
	~CAudioSourceStreamWave();

	CAudioMixer		*CreateMixer_Impl( int initialStreamPosition, int skipInitialSamples, bool bUpdateDelayForChoreo, SoundError &soundError );
	int				GetOutputData_Impl( void **pData, int64 samplePosition, int sampleCount, char copyBuf[AUDIOSOURCE_COPYBUF_SIZE] );
	void			ParseChunk_Impl( IterateRIFF &walk, int chunkName );
	bool			IsStreaming_Impl( void ) { return true; }

	int		GetCacheStatus_Impl( void );

	// the streaming data source (see CAudioSource::UpdateLoopingSamplePosition)
	int64 UpdateLoopingSamplePosition_Impl( int64 samplePosition )
	{
		return ConvertLoopedPosition( samplePosition );
	}
	void UpdateSamples_Impl( char *pData, int sampleCount )
	{
		ConvertSamples( pData, sampleCount );
	}
	int GetLoopingInfo_Impl( int *pLoopBlock, int *pNumLeadingSamples, int *pNumTrailingSamples )
	{
		return CAudioSourceWave::GetLoopingInfo_Impl( pLoopBlock, pNumLeadingSamples, pNumTrailingSamples );
	}

	void Prefetch_Impl();

	int	SampleToStreamPosition_Impl( int samplePosition );
	int	StreamToSamplePosition_Impl( int streamPosition );

private:
	CAudioSourceStreamWave( const CAudioSourceStreamWave & ); // not implemented, not accessible

	// We need this for -tools mode to get access to the raw samples
	FileHandle_t		m_hWaveFileAccess;
};


//-----------------------------------------------------------------------------
// Purpose: An MP3 played from memory. Creating the source only reads the file's headers (every sound a
// map precaches gets a source, and decoding them all would stall the load for seconds); the first
// mixer decodes it to 16-bit PCM, which then stays until the source is freed. The music kits are tens
// of seconds long, so the plain memory mixer plays the PCM: no sound cache, wave cache or streaming.
//-----------------------------------------------------------------------------
class CAudioSourceMP3 : public CAudioSourceWave
{
public:
	CAudioSourceMP3( CSfxTable *pSfx, int sampleRate, int channels, int sampleCount );
	~CAudioSourceMP3();

	CAudioMixer		*CreateMixer_Impl( int initialStreamPosition, int skipInitialSamples, bool bUpdateDelayForChoreo, SoundError &soundError );
	int				GetOutputData_Impl( void **pData, int64 samplePosition, int sampleCount, char copyBuf[AUDIOSOURCE_COPYBUF_SIZE] );

	// Never in the sound cache.
	bool			IsAsyncLoad_Impl() { return false; }
	void			CheckAudioSourceCache_Impl() {}
	void			Prefetch_Impl() {}

private:
	CAudioSourceMP3( const CAudioSourceMP3 & ); // not implemented, not accessible

	bool Decode();

	std::vector< std::int16_t >	m_pcm;
	bool						m_bDecodeFailed;
};


// ------------------------------------------------------------------------- //
// CAudioSourceVoice.
// This feeds the data from an incoming voice channel (a guy on the server
// who is speaking) into the sound engine.
// ------------------------------------------------------------------------- //

class CAudioSourceVoice : public CAudioSourceWave
{
public:
								CAudioSourceVoice(CSfxTable *pSfx, int iEntity);
								~CAudioSourceVoice();
	
	int					GetType_Impl( void )
	{
		return AUDIO_SOURCE_VOICE;
	}
	void				GetCacheData_Impl( CAudioSourceCachedInfo *info )
	{
		contract_assert( 0 );
	}


	CAudioMixer			*CreateMixer_Impl( int initialStreamPosition, int skipInitialSamples, bool bUpdateDelayForChoreo, SoundError &soundError );
	int					GetOutputData_Impl( void **pData, int64 samplePosition, int sampleCount, char copyBuf[AUDIOSOURCE_COPYBUF_SIZE] );
	int					SampleRate_Impl( void );
	
	// Sample size is in bytes.  It will not be accurate for compressed audio.  This is a best estimate.
	// The compressed audio mixers understand this, but in general do not assume that SampleSize() * SampleCount() = filesize
	// or even that SampleSize() is 100% accurate due to compression.
	int					SampleSize_Impl( void );

	// Total number of samples in this source.  NOTE: Some sources are infinite (mic input), they should return
	// a count equal to one second of audio at their current rate.
	int					SampleCount_Impl( void );

	bool				IsVoiceSource_Impl()				{return true;}
	bool				IsPlayerVoice_Impl()				{return true;}

	bool				IsLooped_Impl()					{return false;}
	bool				IsStreaming_Impl()				{return true;}
	bool				IsStereoWav_Impl()				{return false;}
	int					GetCacheStatus_Impl()			{return AUDIO_IS_LOADED;}
	void				CacheLoad_Impl()					{}
	void				CacheUnload_Impl()				{}
	CSentence			*GetSentence_Impl()				{return nullptr;}
	int					GetQuality_Impl()				{ return 0; }

	int					ZeroCrossingBefore_Impl( int sample )	{return sample;}
	int					ZeroCrossingAfter_Impl( int sample )		{return sample;}
	
	// mixer's references
	void				ReferenceAdd_Impl( CAudioMixer *pMixer );
	void				ReferenceRemove_Impl( CAudioMixer *pMixer );

	// check reference count, return true if nothing is referencing this
	bool				CanDelete_Impl();

	void				Prefetch_Impl() {}

	// Nothing, not a cache object...
	void				CheckAudioSourceCache_Impl() {} 

private:
	CAudioSourceVoice( const CAudioSourceVoice & );

	// Which entity's voice this is for.
	int							m_iChannel;
	
	// How many mixers are referencing us.
	int							m_refCount;
};




PathTypeFilter_t GetAudioPathFilter();

// The closed set of audio sources; CAudioSource's dispatchers are in snd_wave_source.cpp.
inline constexpr std::meta::info kAudioSources[] = {
	^^CAudioSourceMemWave,
	^^CAudioSourceStreamWave,
	^^CAudioSourceMP3,
	^^CAudioSourceVoice,
};
using AudioSourceKinds = ks::closed_set< ^^CAudioSource, kAudioSources >;
