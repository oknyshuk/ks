// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

//! MP3 decoding for the sound engine: a whole file in, 16-bit PCM out. The music kits are short
//! enough (tens of seconds) that decoding once at load beats streaming a decoder through the mixer.

use nanomp3::{Channels, decode_all};

/// What a file will decode to, found without decoding it.
#[derive(Debug)]
pub struct Info {
    pub sample_rate: u32,
    pub channels: u8,
    /// Samples per channel, before any gapless trim.
    pub frames: Option<u64>,
}

/// A decoded file: interleaved 16-bit samples.
#[derive(Debug)]
pub struct Pcm {
    pub sample_rate: u32,
    pub channels: u8,
    pub samples: Vec<i16>,
    /// Decoding stopped early because the format changed mid-stream; `samples` is what came before.
    pub truncated: bool,
}

#[derive(Debug, PartialEq, Eq)]
pub enum Error {
    /// No MPEG audio frames (not an MP3, or a corrupt one).
    NoAudio,
}

/// Whether `data`, the start of a file, looks like MPEG audio (an `ID3v2` tag or frame sync).
#[must_use]
pub fn detect(data: &[u8]) -> bool {
    nanomp3::detect(data)
}

/// The format and length of a file from its frame headers, without decoding.
///
/// The length is before the gapless trim that [`decode`] applies, so it can
/// exceed the decoded length by the encoder delay and padding (a couple of thousand samples).
///
/// # Errors
/// [`Error::NoAudio`] when the data has no MPEG audio.
pub fn probe(data: &[u8]) -> Result<Info, Error> {
    let mut frames = nanomp3::frames(data).peekable();
    let first = frames.peek().ok_or(Error::NoAudio)?;
    let (sample_rate, channels) = (first.sample_rate, first.channels.num());
    let total = frames.filter(|f| f.sample_rate == sample_rate && f.channels.num() == channels).map(|f| f.samples as u64).sum();
    Ok(Info { sample_rate, channels, frames: Some(total) })
}

/// Decodes a whole MP3 file: tags are skipped and the encoder delay and padding are trimmed
/// (gapless) when the stream carries a LAME tag.
///
/// # Errors
/// [`Error::NoAudio`] when nothing could be decoded.
pub fn decode(data: &[u8]) -> Result<Pcm, Error> {
    let decoded = decode_all::<i16>(data);
    let channels = match decoded.channels {
        Some(Channels::Mono) => 1,
        Some(Channels::Stereo) => 2,
        None => return Err(Error::NoAudio),
    };
    if decoded.samples.is_empty() || decoded.sample_rate == 0 {
        return Err(Error::NoAudio);
    }
    Ok(Pcm { sample_rate: decoded.sample_rate, channels, samples: decoded.samples, truncated: decoded.format_changed })
}

#[cfg(test)]
mod tests {
    use super::*;

    /// MPEG-1 Layer III, 128 kbps, 44.1 kHz, stereo, no padding: 417 bytes a frame. An all-zero
    /// payload is a valid frame that decodes to silence.
    fn silent_frames(count: usize) -> Vec<u8> {
        let mut out = Vec::new();
        for _ in 0..count {
            let start = out.len();
            out.extend_from_slice(&[0xFF, 0xFB, 0x90, 0x00]);
            out.resize(start + 417, 0);
        }
        out
    }

    #[test]
    fn decodes_silence() {
        let data = silent_frames(8);
        assert!(detect(&data));
        let pcm = decode(&data).expect("frames decode");
        assert_eq!((pcm.sample_rate, pcm.channels), (44100, 2));
        assert!(pcm.samples.len() >= 1152 * 2);
        assert_eq!(pcm.samples.len() % (1152 * 2), 0);
        assert!(pcm.samples.iter().all(|&s| s == 0));
        assert!(!pcm.truncated);
    }

    #[test]
    fn probes_without_decoding() {
        let info = probe(&silent_frames(8)).expect("frames probe");
        assert_eq!((info.sample_rate, info.channels), (44100, 2));
        assert!(info.frames.is_some_and(|frames| frames >= 1152));
    }

    #[test]
    fn rejects_non_mpeg() {
        let riff = b"RIFF\x24\0\0\0WAVEfmt \x10\0\0\0\x01\0\x01\0\x44\xAC\0\0\x88\x58\x01\0\x02\0\x10\0data\0\0\0\0";
        assert!(!detect(riff));
        assert_eq!(decode(riff).unwrap_err(), Error::NoAudio);
        assert_eq!(decode(&[]).unwrap_err(), Error::NoAudio);
        assert_eq!(probe(riff).unwrap_err(), Error::NoAudio);
    }
}
