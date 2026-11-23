// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.platform;
#include "audio/public/ivoicecodec.h"
import std;
#include "voice_codecs/celt/voiceencoder_celt.h"

#ifndef min
	#define min(a,b) ((a) < (b) ? (a) : (b))
#endif

CVoiceCodec::CVoiceCodec()
{
	m_nEncodeBufferSamples = 0;
	m_nRawBytes = m_nRawSamples = m_nEncodedBytes = 0;
	m_pFrameEncoder = new VoiceEncoder_Celt;
}

CVoiceCodec::~CVoiceCodec()
{
	if(m_pFrameEncoder)
		m_pFrameEncoder->Release();
}

bool CVoiceCodec::Init( int quality )
{
	if(m_pFrameEncoder && m_pFrameEncoder->Init(quality, m_nRawBytes, m_nEncodedBytes))
	{
		m_nRawSamples = m_nRawBytes >> 1;
		contract_assert( m_nRawBytes <= MAX_FRAMEBUFFER_SAMPLES && m_nEncodedBytes <= MAX_FRAMEBUFFER_SAMPLES );
		return true;
	}
	else
	{
		if(m_pFrameEncoder)
			m_pFrameEncoder->Release();

		m_pFrameEncoder = nullptr;
		return false;
	}
}

void CVoiceCodec::Release()
{
	delete this;
}

int CVoiceCodec::Compress(const char *pUncompressedBytes, int nSamples, char *pCompressed, int maxCompressedBytes, bool bFinal)
{
	if(!m_pFrameEncoder)
		return 0;

	const short *pUncompressed = (const short*)pUncompressedBytes;

	int nCompressedBytes = 0;
	while((nSamples + m_nEncodeBufferSamples) >= m_nRawSamples && (maxCompressedBytes - nCompressedBytes) >= m_nEncodedBytes)
	{
		// Get the data block out.
		short samples[MAX_FRAMEBUFFER_SAMPLES];
		std::memcpy(samples, m_EncodeBuffer, m_nEncodeBufferSamples*BYTES_PER_SAMPLE);
		std::memcpy(&samples[m_nEncodeBufferSamples], pUncompressed, (m_nRawSamples - m_nEncodeBufferSamples) * BYTES_PER_SAMPLE);
		nSamples -= m_nRawSamples - m_nEncodeBufferSamples;
		pUncompressed += m_nRawSamples - m_nEncodeBufferSamples;
		m_nEncodeBufferSamples = 0;
		
		// Compress it.
		m_pFrameEncoder->EncodeFrame((const char*)samples, &pCompressed[nCompressedBytes]);
		nCompressedBytes += m_nEncodedBytes;
	}

	// Store the remaining samples.
	int nNewSamples = min(nSamples, min(m_nRawSamples-m_nEncodeBufferSamples, m_nRawSamples));
	if(nNewSamples)
	{
		std::memcpy(&m_EncodeBuffer[m_nEncodeBufferSamples], &pUncompressed[nSamples - nNewSamples], nNewSamples*BYTES_PER_SAMPLE);
		m_nEncodeBufferSamples += nNewSamples;
	}

	// If it must get the last data, just pad with zeros..
	if(bFinal && m_nEncodeBufferSamples && (maxCompressedBytes - nCompressedBytes) >= m_nEncodedBytes)
	{
		std::memset(&m_EncodeBuffer[m_nEncodeBufferSamples], 0, (m_nRawSamples - m_nEncodeBufferSamples) * BYTES_PER_SAMPLE);
		m_pFrameEncoder->EncodeFrame((const char*)m_EncodeBuffer, &pCompressed[nCompressedBytes]);
		nCompressedBytes += m_nEncodedBytes;
		m_nEncodeBufferSamples = 0;
	}

	return nCompressedBytes;
}

int CVoiceCodec::Decompress(const char *pCompressed, int compressedBytes, char *pUncompressed, int maxUncompressedBytes)
{
	if(!m_pFrameEncoder)
		return 0;

	contract_assert( (compressedBytes % m_nEncodedBytes) == 0 );
	int nDecompressedBytes = 0;
	int curCompressedByte = 0;
	while((compressedBytes - curCompressedByte)  >= m_nEncodedBytes && (maxUncompressedBytes - nDecompressedBytes) >= m_nRawBytes)
	{
		m_pFrameEncoder->DecodeFrame( pCompressed ? &pCompressed[curCompressedByte] : nullptr, &pUncompressed[nDecompressedBytes]);
		curCompressedByte += m_nEncodedBytes;
		nDecompressedBytes += m_nRawBytes;
	}

	return nDecompressedBytes / BYTES_PER_SAMPLE;
}

bool CVoiceCodec::ResetState()
{
	if(m_pFrameEncoder)
		return m_pFrameEncoder->ResetState();
	else
		return false;
}

