



import ks.platform;

#include "snd_stubs.h"

#include "audio/private/posix_stubs.h"

import std;


IEngineVoice *Audio_GetEngineVoiceStub()
{
	static IEngineVoice s_EngineVoiceStub;
	return &s_EngineVoiceStub;
}
