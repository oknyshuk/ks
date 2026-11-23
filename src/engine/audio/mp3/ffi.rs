// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

//! The C++ face of `ks_mp3`, compiled into the `ks` crate.

use ffi::{Mp3, Mp3Info};

#[cxx::bridge(namespace = "ks::mp3")]
#[allow(unreachable_pub, unused_qualifications, let_underscore_drop, reason = "cxx expansion")]
mod ffi {
    /// `channels` 0: nothing decoded (`pcm` is empty).
    struct Mp3 {
        sample_rate: u32,
        channels: u32,
        /// Interleaved samples.
        pcm: Vec<i16>,
        /// Decoding stopped early on a format change; `pcm` is the audio before it.
        truncated: bool,
    }

    /// `channels` 0: no audio. `frames` (samples per channel) 0: unknown.
    struct Mp3Info {
        sample_rate: u32,
        channels: u32,
        frames: u64,
    }

    extern "Rust" {
        /// Whether `data`, the start of a file, is MPEG audio rather than e.g. RIFF.
        fn detect(data: &[u8]) -> bool;
        /// The format and length of an MP3 file, from its headers alone.
        fn probe(data: &[u8]) -> Mp3Info;
        /// Decodes a whole MP3 file to 16-bit PCM, gapless when the file says how.
        fn decode(data: &[u8]) -> Mp3;
    }
}

fn detect(data: &[u8]) -> bool {
    ks_mp3::detect(data)
}

fn probe(data: &[u8]) -> Mp3Info {
    match ks_mp3::probe(data) {
        Ok(info) => Mp3Info { sample_rate: info.sample_rate, channels: u32::from(info.channels), frames: info.frames.unwrap_or(0) },
        Err(ks_mp3::Error::NoAudio) => Mp3Info { sample_rate: 0, channels: 0, frames: 0 },
    }
}

fn decode(data: &[u8]) -> Mp3 {
    match ks_mp3::decode(data) {
        Ok(pcm) => Mp3 { sample_rate: pcm.sample_rate, channels: u32::from(pcm.channels), pcm: pcm.samples, truncated: pcm.truncated },
        Err(ks_mp3::Error::NoAudio) => Mp3 { sample_rate: 0, channels: 0, pcm: Vec::new(), truncated: false },
    }
}
