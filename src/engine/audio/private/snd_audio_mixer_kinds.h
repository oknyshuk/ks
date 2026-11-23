// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

#pragma once

// The closed set of mixers; CAudioMixer's dispatchers are in snd_wave_mixer.cpp.

#include "snd_wave_mixer_private.h"
#include "snd_wave_mixer_adpcm.h"
#include "snd_sentence_mixer.h"
import std;
import ks.tier1.closed_set;

inline constexpr std::meta::info kAudioMixers[] = {
	^^CAudioMixerWavePCM,
	^^CAudioMixerWaveADPCM,
	^^CSentenceMixer,
};

using AudioMixerKinds = ks::closed_set< ^^CAudioMixer, kAudioMixers >;
