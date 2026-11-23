#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: Define the IVoiceCodec interface.

import std;
import ks.platform;

inline constexpr auto BYTES_PER_SAMPLE = 2;



// Codecs are guaranteed to be called with the exact output from Compress into Decompress (ie:
// data won't be stuck together and sent to Decompress).

// Decompress is not guaranteed to be called in any specific order relative to Compress, but 
// Codecs maintain state between calls, so it is best to call Compress with consecutive voice data
// and decompress likewise. If you call it out of order, it will sound wierd. 

// In the same vein, calling Decompress twice with the same data is a bad idea since the state will be
// expecting the next block of data, not the same block.

// The one voice codec: it queues sound data until it has a full frame for the frame encoder
// (VoiceEncoder_Celt), then compresses it; same thing for decompression.
class VoiceEncoder_Celt;

class CVoiceCodec
{
public:
	enum {MAX_FRAMEBUFFER_SAMPLES=1024};

	CVoiceCodec();
	~CVoiceCodec();

	// Initialize the object. The uncompressed format is always 8-bit signed mono.
	bool	Init( int quality );

	// Use this to delete the object.
	void	Release();

	// Compress the voice data.
	// pUncompressed		-	16-bit signed mono voice data.
	// maxCompressedBytes	-	The length of the pCompressed buffer. Don't exceed this.
	// bFinal        		-	Set to true on the last call to Compress (the user stopped talking).
	//							Some codecs like big block sizes and will hang onto data you give them in Compress calls.
	//							When you call with bFinal, the codec will give you compressed data no matter what.
	// Return the number of bytes you filled into pCompressed.
	int		Compress(const char *pUncompressed, int nSamples, char *pCompressed, int maxCompressedBytes, bool bFinal);

	// Decompress voice data. pUncompressed is 16-bit signed mono.
	int		Decompress(const char *pCompressed, int compressedBytes, char *pUncompressed, int maxUncompressedBytes);

	// Some codecs maintain state between Compress and Decompress calls. This should clear that state.
	bool	ResetState();

private:
	// The codec encodes and decodes samples in fixed-size blocks, so we queue up uncompressed and decompressed data 
	// until we have blocks large enough to give to the codec.
	short				m_EncodeBuffer[MAX_FRAMEBUFFER_SAMPLES];
	int					m_nEncodeBufferSamples;

	VoiceEncoder_Celt	*m_pFrameEncoder;
	int					m_nRawBytes, m_nRawSamples;
	int					m_nEncodedBytes;
};
