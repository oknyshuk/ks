#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// A frame encoder is a codec that encodes and decodes data in fixed-size frames.
// CVoiceCodec handles queuing of data.

typedef struct CELTEncoder CELTEncoder;
typedef struct CELTDecoder CELTDecoder;
typedef struct CELTMode CELTMode;

class VoiceEncoder_Celt
{
public:
	VoiceEncoder_Celt();
	~VoiceEncoder_Celt();

	// Interfaces IFrameDecoder

	bool Init(int quality, int &rawFrameSize, int &encodedFrameSize);
	void Release();
	void DecodeFrame(const char *pCompressed, char *pDecompressedBytes);
	void EncodeFrame(const char *pUncompressedBytes, char *pCompressed);
	bool ResetState();

private:

	bool	InitStates();
	void	TermStates();
		
	CELTEncoder *m_EncoderState;	// Celt internal encoder state
	CELTDecoder *m_DecoderState; // Celt internal decoder state
	CELTMode	*m_Mode;

	int m_iVersion;
};

