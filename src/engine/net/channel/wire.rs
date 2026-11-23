// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

//! Byte layout of a channel datagram (little-endian, LEB128 varints):
//! `seq u32, session u32, count u8 (0 = whole), [index u8 if count >= 2]`, then the packet (whole,
//! or split at `mtu - FRAGMENT_HEADER` boundaries across the fragments):
//! `ack u32, ack_bits u32, choked u8, nrel varint, nrel × (lane u8, offset varint, len varint, bytes),
//! nbits varint, ceil(nbits / 8) bytes`. Parsing only validates; callers apply afterwards.

use super::{Lane, MAX_UNRELIABLE};

pub(crate) const DATAGRAM_HEADER: usize = 9;
pub(crate) const FRAGMENT_HEADER: usize = 10;
pub(crate) const PACKET_HEADER: usize = 9;
pub(crate) const CHUNK_HEADER: usize = 1 + 10 + 5;
pub(crate) const MAX_FRAGMENTS: usize = 255;

#[derive(Clone, Copy)]
pub(crate) struct Reader<'a>(pub(crate) &'a [u8]);

impl<'a> Reader<'a> {
    pub(crate) fn bytes(&mut self, n: usize) -> Option<&'a [u8]> {
        let (head, rest) = self.0.split_at_checked(n)?;
        self.0 = rest;
        Some(head)
    }

    pub(crate) fn u8(&mut self) -> Option<u8> {
        let (&b, rest) = self.0.split_first()?;
        self.0 = rest;
        Some(b)
    }

    pub(crate) fn u32(&mut self) -> Option<u32> {
        let (b, rest) = self.0.split_first_chunk()?;
        self.0 = rest;
        Some(u32::from_le_bytes(*b))
    }

    /// A varint of at most `bits` value bits (32 or 64): ≤ 5 or ≤ 10 bytes, no lost bits.
    pub(crate) fn varint(&mut self, bits: u32) -> Option<u64> {
        let mut value = 0u64;
        for i in 0..bits.div_ceil(7) {
            let b = self.u8()?;
            let part = u64::from(b & 0x7f);
            let shift = 7 * i;
            if (part << shift) >> shift != part {
                return None;
            }
            value |= part << shift;
            if b & 0x80 == 0 {
                return (bits >= 64 || value >> bits == 0).then_some(value);
            }
        }
        None
    }

    pub(crate) fn varint32(&mut self) -> Option<usize> {
        self.varint(32).and_then(|v| usize::try_from(v).ok())
    }
}

pub(crate) fn put_varint(out: &mut Vec<u8>, mut v: u64) {
    while v >= 0x80 {
        out.push(low7(v) | 0x80);
        v >>= 7;
    }
    out.push(low7(v));
}

fn low7(v: u64) -> u8 {
    u8::try_from(v & 0x7f).unwrap_or(0)
}

pub(crate) struct Datagram<'a> {
    pub(crate) seq: u32,
    pub(crate) session: u32,
    /// (index, count)
    pub(crate) fragment: Option<(u8, u8)>,
    pub(crate) body: &'a [u8],
}

pub(crate) fn datagram(buf: &[u8]) -> Option<Datagram<'_>> {
    let mut r = Reader(buf);
    let seq = r.u32().filter(|&s| s > 0 && i32::try_from(s).is_ok())?;
    let session = r.u32()?;
    let fragment = match r.u8()? {
        0 => None,
        1 => return None,
        count => Some((r.u8().filter(|&i| i < count)?, count)),
    };
    Some(Datagram { seq, session, fragment, body: r.0 })
}

#[derive(Clone, Copy)]
pub(crate) struct Chunk<'a> {
    pub(crate) lane: Lane,
    pub(crate) offset: u64,
    pub(crate) data: &'a [u8],
}

fn chunk<'a>(r: &mut Reader<'a>) -> Option<Chunk<'a>> {
    let lane = Lane::from_wire(r.u8()?)?;
    let offset = r.varint(64)?;
    let len = r.varint32().filter(|&n| n > 0)?;
    offset.checked_add(u64::try_from(len).ok()?)?;
    Some(Chunk { lane, offset, data: r.bytes(len)? })
}

/// The chunks of a validated packet.
#[derive(Clone)]
pub(crate) struct Chunks<'a> {
    r: Reader<'a>,
    left: usize,
}

impl<'a> Iterator for Chunks<'a> {
    type Item = Chunk<'a>;

    fn next(&mut self) -> Option<Chunk<'a>> {
        self.left = self.left.checked_sub(1)?;
        chunk(&mut self.r)
    }
}

pub(crate) struct Packet<'a> {
    pub(crate) ack: u32,
    pub(crate) ack_bits: u32,
    pub(crate) choked: u8,
    pub(crate) chunks: Chunks<'a>,
    pub(crate) nbits: u32,
    /// All of the unreliable bytes when `whole`, else the first slice (shorter than the total).
    pub(crate) unreliable: &'a [u8],
}

pub(crate) fn packet(body: &[u8], whole: bool) -> Option<Packet<'_>> {
    let mut r = Reader(body);
    let (ack, ack_bits, choked) = (r.u32()?, r.u32()?, r.u8()?);
    let nrel = r.varint32().filter(|&n| n <= r.0.len() / 3)?;
    let chunks = Chunks { r, left: nrel };
    for _ in 0..nrel {
        chunk(&mut r)?;
    }
    let nbits = u32::try_from(r.varint(32)?).ok()?;
    let bytes = usize::try_from(nbits.div_ceil(8)).ok().filter(|&n| n <= MAX_UNRELIABLE)?;
    let fits = if whole { r.0.len() == bytes } else { r.0.len() < bytes };
    fits.then_some(Packet { ack, ack_bits, choked, chunks, nbits, unreliable: r.0 })
}
