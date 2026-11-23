// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

#![allow(unsafe_code, reason = "cxx bridges expand to unsafe")]

#[path = "engine/net/ffi.rs"]
mod net;

#[path = "engine/audio/mp3/ffi.rs"]
mod mp3;
