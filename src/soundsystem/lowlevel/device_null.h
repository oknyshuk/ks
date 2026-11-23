// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

#pragma once

#include "soundsystem/lowlevel.h"

// The device used when sound is disabled: IAudioDevice2's default implementations.
class CAudioDeviceNull2 : public IAudioDevice2
{
public:
	CAudioDeviceNull2();
	~CAudioDeviceNull2() = default;
};
