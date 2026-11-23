// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

#pragma once

// The closed set of audio output devices; IAudioDevice2's dispatchers are in device_null.cpp.

#include "device_null.h"
#include "device_sdl.h"
import std;
import ks.tier1.closed_set;

inline constexpr std::meta::info kAudioDevices[] = {
	^^CAudioDeviceNull2,
	^^CAudioSDL,
};

using AudioDeviceKinds = ks::closed_set< ^^IAudioDevice2, kAudioDevices >;
