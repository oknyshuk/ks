// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

//! A net channel's packet layer, sans-IO.
//!
//! Sequencing and acks, two reliable record lanes (messages, files) and an unreliable payload per
//! packet, fragmented to the mtu. Fragment 0 carries the header and every reliable chunk, so acks
//! and reliable data never wait for the rest.

mod lanes;
mod wire;

use std::collections::VecDeque;

use lanes::{RecvLane, SendLane};
use wire::{CHUNK_HEADER, DATAGRAM_HEADER, FRAGMENT_HEADER, MAX_FRAGMENTS, PACKET_HEADER, Packet};

use crate::NET_MAX_PAYLOAD;

pub const MESSAGE_CAP: usize = 4 << 20;
pub const FILE_CAP: usize = 64 << 20;
pub const MIN_MTU: usize = 576;
pub const MAX_MTU: usize = 65_507;
pub const DEFAULT_MTU: usize = 1200;
pub(crate) const MAX_UNRELIABLE: usize = NET_MAX_PAYLOAD;
const MAX_MESSAGE_BITS: u64 = NET_MAX_PAYLOAD as u64 * 8;
const MAX_FILE_BITS: u64 = FILE_CAP as u64 * 8;
const MAX_NAME: usize = 255;
const FILE_HEADER: usize = 4 + 1 + 1;
const FLIGHT_CAP: usize = 1024;
const MIN_RTO: f64 = 0.1;
const MAX_RTO: f64 = 2.0;
const MAX_BACKOFF: f64 = 64.0;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Lane {
    Message,
    File,
}

impl Lane {
    const fn index(self) -> usize {
        self as usize
    }

    pub(crate) const fn from_wire(b: u8) -> Option<Self> {
        match b {
            0 => Some(Self::Message),
            1 => Some(Self::File),
            _ => None,
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum RecvStatus {
    #[default]
    Drop,
    /// Accepted, the packet isn't complete yet.
    Pending,
    /// The packet is complete: its unreliable payload is available.
    Packet,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum Discard {
    #[default]
    None,
    Malformed,
    Session,
    Stale,
    Fragment,
    Ack,
}

/// What a datagram did. `header`: this datagram carried a new packet header (ack, reliable
/// chunks, choke), described by `ack`, `choked` and `dropped` (= seq gap − 1 − choked).
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct Recv {
    pub status: RecvStatus,
    pub header: bool,
    pub seq: u32,
    pub ack: u32,
    pub choked: u8,
    pub dropped: u32,
    pub unreliable_bits: u32,
    pub discard: Discard,
}

/// `seq` 0: nothing was written.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct Sent {
    pub seq: u32,
    pub datagrams: u32,
    pub bytes: u32,
    /// False if the unreliable payload was invalid or too large for 255 fragments and left out.
    pub unreliable: bool,
}

#[derive(Debug, Clone, PartialEq, Eq, Default)]
pub struct FileRecord {
    pub id: u32,
    pub flags: u8,
    /// Empty for an `EnqueueVeryLargeAsyncTransfer` message block.
    pub name: Vec<u8>,
    pub data: Vec<u8>,
}

struct Flight {
    seq: u32,
    at: f64,
    chunks: [Option<(u64, u64)>; 2],
    /// Counts for loss detection; cleared by a timeout.
    live: bool,
}

struct Slot {
    seq: u32,
    count: u8,
    /// The length of every datagram but the last.
    frame: Option<usize>,
    last_len: Option<usize>,
    parts: Vec<Option<Vec<u8>>>,
    stored: usize,
    head: Option<(u32, Recv)>,
}

impl Slot {
    fn new(seq: u32, count: u8) -> Self {
        Self { seq, count, frame: None, last_len: None, parts: vec![None; usize::from(count)], stored: 0, head: None }
    }

    fn check(&self, index: u8, count: u8, len: usize, body: usize) -> Result<(), Discard> {
        let last = index + 1 == count;
        let fits =
            if last { self.frame.is_none_or(|f| len <= f) } else { self.frame.is_none_or(|f| len == f) && self.last_len.is_none_or(|l| l <= len) };
        let fresh = self.parts.get(usize::from(index)).is_some_and(Option::is_none);
        (count == self.count && fresh && fits && self.stored + body <= MAX_UNRELIABLE).then_some(()).ok_or(Discard::Fragment)
    }

    fn store(&mut self, index: u8, len: usize, body: &[u8]) {
        if index + 1 == self.count {
            self.last_len = Some(len);
        } else {
            self.frame = Some(len);
        }
        self.stored += body.len();
        if let Some(part) = self.parts.get_mut(usize::from(index)) {
            *part = Some(body.to_vec());
        }
    }

    fn complete(&self) -> bool {
        self.head.is_some() && self.parts.iter().all(Option::is_some)
    }
}

pub struct Channel {
    session: u32,
    loopback: bool,
    mtu: usize,
    budget: usize,
    background: bool,
    next_seq: u32,
    choked: u8,
    last_sent: u32,
    peer_seq: u32,
    peer_bits: u32,
    peer_ack: u32,
    send: [SendLane; 2],
    recv: [RecvLane; 2],
    flight: VecDeque<Flight>,
    srtt: f64,
    rttvar: f64,
    sampled: bool,
    backoff: f64,
    slot: Option<Slot>,
    unreliable: Vec<u8>,
    unreliable_bits: Option<u32>,
    scratch: Vec<u8>,
}

fn wide_bits(bytes: usize) -> u64 {
    u64::try_from(bytes).map_or(u64::MAX, |n| n.saturating_mul(8))
}

fn unreliable_bytes(bits: &[u8], nbits: u32) -> Option<&[u8]> {
    bits.get(..usize::try_from(nbits.div_ceil(8)).ok().filter(|&n| n <= MAX_UNRELIABLE)?)
}

const fn tail_mask(nbits: u64) -> u8 {
    match nbits % 8 {
        0 => 0xff,
        r => (1u8 << r) - 1,
    }
}

impl Channel {
    /// `session`: the connection challenge, the same on both ends. Loopback channels never fragment.
    #[must_use]
    pub const fn new(session: u32, loopback: bool) -> Self {
        Self {
            session,
            loopback,
            mtu: if loopback { usize::MAX } else { DEFAULT_MTU },
            budget: NET_MAX_PAYLOAD,
            background: false,
            next_seq: 1,
            choked: 0,
            last_sent: 0,
            peer_seq: 0,
            peer_bits: 0,
            peer_ack: 0,
            send: [SendLane::new(MESSAGE_CAP), SendLane::new(FILE_CAP)],
            recv: [RecvLane::new(MAX_MESSAGE_BITS, false, 2 * MESSAGE_CAP), RecvLane::new(MAX_FILE_BITS, true, 2 * FILE_CAP)],
            flight: VecDeque::new(),
            srtt: 0.0,
            rttvar: 0.0,
            sampled: false,
            backoff: 1.0,
            slot: None,
            unreliable: Vec::new(),
            unreliable_bits: None,
            scratch: Vec::new(),
        }
    }

    /// Datagram size limit, clamped to [`MIN_MTU`, `MAX_MTU`]; ignored on loopback.
    pub fn set_mtu(&mut self, mtu: usize) {
        if !self.loopback {
            self.mtu = mtu.clamp(MIN_MTU, MAX_MTU);
        }
    }

    /// Reliable bytes per packet, further limited to what fits in fragment 0.
    pub fn set_reliable_budget(&mut self, bytes: usize) {
        self.budget = bytes.clamp(1, NET_MAX_PAYLOAD);
    }

    /// Background mode: the file lane gets an eighth to a quarter of the budget, else at least a quarter.
    pub const fn set_background(&mut self, on: bool) {
        self.background = on;
    }

    /// Queues `nbits` of `data` as one message record. False if `data` is short, the record
    /// exceeds `NET_MAX_PAYLOAD` or the lane is full. Empty records are ignored.
    pub fn queue_message(&mut self, data: &[u8], nbits: u32) -> bool {
        if nbits == 0 {
            return true;
        }
        let body = data.get(..usize::try_from(nbits.div_ceil(8)).unwrap_or(usize::MAX));
        let mut header = Vec::with_capacity(5);
        wire::put_varint(&mut header, u64::from(nbits));
        body.is_some_and(|body| u64::from(nbits) <= MAX_MESSAGE_BITS && self.send[0].push(&[&header, body], tail_mask(nbits.into())))
    }

    /// Queues a file record; an empty `name` marks a message block. False if the name is invalid
    /// (NUL, > 255 bytes) or the lane is full.
    pub fn queue_file(&mut self, id: u32, name: &[u8], flags: u8, data: &[u8]) -> bool {
        let len = FILE_HEADER.saturating_add(name.len()).saturating_add(data.len());
        let nbits = u64::try_from(len).map_or(u64::MAX, |n| n.saturating_mul(8));
        let mut header = Vec::with_capacity(16);
        wire::put_varint(&mut header, nbits);
        header.extend_from_slice(&id.to_le_bytes());
        header.push(flags);
        name.len() <= MAX_NAME && !name.contains(&0) && nbits <= MAX_FILE_BITS && self.send[1].push(&[&header, name, &[0], data], 0xff)
    }

    /// Largest file the peer may send us (bytes of data); a bigger record breaks the channel.
    pub fn set_file_cap(&mut self, bytes: usize) {
        let bits = wide_bits(FILE_HEADER + MAX_NAME + 1 + bytes.max(NET_MAX_PAYLOAD)).min(MAX_FILE_BITS);
        self.recv[1].set_cap(bits);
    }

    /// Consumes a seq without sending (`SetChoked`); the next packet reports it. 0 when exhausted.
    pub fn choke(&mut self) -> u32 {
        let seq = self.next_seq;
        if i32::try_from(seq).is_err() {
            return 0;
        }
        self.next_seq += 1;
        self.choked = self.choked.saturating_add(1);
        seq
    }

    /// Bytes `write()` may need in `out`.
    #[must_use]
    pub fn write_capacity(&self) -> usize {
        let packet = PACKET_HEADER + 1 + 2 * CHUNK_HEADER + self.reliable_room() + 5 + MAX_UNRELIABLE;
        if self.loopback { DATAGRAM_HEADER + packet } else { (packet + MAX_FRAGMENTS * FRAGMENT_HEADER).min(MAX_FRAGMENTS * self.mtu) }
    }

    /// Unreliable bytes the next packet can always carry at this mtu and budget.
    #[must_use]
    pub fn unreliable_capacity(&self) -> usize {
        if self.loopback {
            return MAX_UNRELIABLE;
        }
        let fixed = PACKET_HEADER + 1 + 2 * CHUNK_HEADER + self.reliable_room() + 5;
        (MAX_FRAGMENTS * (self.mtu - FRAGMENT_HEADER)).saturating_sub(fixed).min(MAX_UNRELIABLE)
    }

    fn reliable_room(&self) -> usize {
        let overhead = FRAGMENT_HEADER + PACKET_HEADER + 1 + 2 * CHUNK_HEADER + 5;
        self.budget.min(self.mtu.saturating_sub(overhead))
    }

    /// A loopback packet stays within `NET_MAX_PAYLOAD` bytes of reliable and unreliable data.
    fn shares(&self, unreliable: usize) -> [usize; 2] {
        let room = if self.loopback { self.reliable_room().min(NET_MAX_PAYLOAD.saturating_sub(unreliable)) } else { self.reliable_room() };
        let (m, f) = (self.send[0].unsent(), self.send[1].unsent());
        if self.background {
            let m = m.min(room - f.min(room / 8));
            return [m, f.min(room - m).min(room / 4)];
        }
        let floor = if f > 0 { f.min(room / 4) } else { 0 };
        let m = m.min(room - floor);
        [m, f.min(room - m)]
    }

    /// Builds the next packet (reliable chunks, then `nbits` of `bits`) into `out`, one datagram
    /// per `lens` entry, back to back. Fails (seq 0, no state change) if `out` or `lens` is short.
    pub fn write(&mut self, now: f64, bits: &[u8], nbits: u32, out: &mut [u8], lens: &mut [u32]) -> Sent {
        let seq = self.next_seq;
        if i32::try_from(seq).is_err() {
            return Sent::default();
        }
        self.check_timeout(now);
        let shares = self.shares(unreliable_bytes(bits, nbits).map_or(0, <[u8]>::len));
        let mut prefix = std::mem::take(&mut self.scratch);
        prefix.clear();
        prefix.extend_from_slice(&self.peer_seq.to_le_bytes());
        prefix.extend_from_slice(&self.peer_bits.to_le_bytes());
        prefix.push(self.choked);
        prefix.push(shares.iter().map(|&n| u8::from(n > 0)).sum());
        for (id, (lane, &n)) in (0u8..).zip(self.send.iter().zip(&shares)).filter(|(_, (_, n))| **n > 0) {
            prefix.push(id);
            wire::put_varint(&mut prefix, lane.cursor);
            wire::put_varint(&mut prefix, n as u64);
            lane.copy(n, &mut prefix);
        }
        let count = |len: usize| if DATAGRAM_HEADER.saturating_add(len) <= self.mtu { 1 } else { len.div_ceil(self.mtu - FRAGMENT_HEADER) };
        let mut payload = unreliable_bytes(bits, nbits).map(|b| (b, nbits));
        if payload.is_some_and(|(b, n)| count(prefix.len() + 5 + b.len()) > MAX_FRAGMENTS || n == 0) {
            payload = None;
        }
        let (body, ubits) = payload.unwrap_or_default();
        wire::put_varint(&mut prefix, u64::from(ubits));
        let len = prefix.len() + body.len();
        let n = count(len);
        let whole = n == 1;
        let header = if whole { DATAGRAM_HEADER } else { FRAGMENT_HEADER };
        let total = len + n * header;
        let sent = if total > out.len() || n > lens.len() {
            Sent::default()
        } else {
            self.emit(seq, &prefix, body, ubits, out, lens);
            Sent { seq, datagrams: u32::try_from(n).unwrap_or(0), bytes: u32::try_from(total).unwrap_or(u32::MAX), unreliable: ubits == nbits }
        };
        self.scratch = prefix;
        if sent.seq != 0 {
            self.commit(now, seq, shares);
        }
        sent
    }

    fn emit(&self, seq: u32, prefix: &[u8], body: &[u8], ubits: u32, out: &mut [u8], lens: &mut [u32]) {
        let len = prefix.len() + body.len();
        let whole = DATAGRAM_HEADER + len <= self.mtu;
        let per = if whole { len } else { self.mtu - FRAGMENT_HEADER };
        let n = if whole { 1 } else { len.div_ceil(per) };
        let mut source = prefix.iter().chain(body).copied();
        let mut at = 0;
        for (index, slot) in lens.iter_mut().take(n).enumerate() {
            let size = per.min(len - index * per);
            let header = if whole { DATAGRAM_HEADER } else { FRAGMENT_HEADER };
            let Some(dgram) = out.get_mut(at..at + header + size) else { return };
            let mut fields = [0u8; FRAGMENT_HEADER];
            fields[..4].copy_from_slice(&seq.to_le_bytes());
            fields[4..8].copy_from_slice(&self.session.to_le_bytes());
            if !whole {
                fields[8] = u8::try_from(n).unwrap_or(0);
                fields[9] = u8::try_from(index).unwrap_or(0);
            }
            for (dst, src) in dgram.iter_mut().zip(fields.iter().take(header).copied().chain(source.by_ref().take(size))) {
                *dst = src;
            }
            *slot = u32::try_from(header + size).unwrap_or(0);
            at += header + size;
        }
        if ubits > 0
            && let Some(last) = at.checked_sub(1).and_then(|i| out.get_mut(i))
        {
            *last &= tail_mask(ubits.into());
        }
    }

    fn commit(&mut self, now: f64, seq: u32, shares: [usize; 2]) {
        let mut chunks = [None; 2];
        for ((lane, n), chunk) in self.send.iter_mut().zip(shares).zip(&mut chunks) {
            if n > 0 {
                *chunk = Some((lane.cursor, n as u64));
                lane.sent(n);
            }
        }
        if self.flight.len() >= FLIGHT_CAP {
            self.flight.pop_front();
        }
        self.flight.push_back(Flight { seq, at: now, chunks, live: true });
        self.next_seq += 1;
        self.last_sent = seq;
        self.choked = 0;
        self.settle();
    }

    fn rto(&self) -> f64 {
        let base = if self.sampled { 4.0f64.mul_add(self.rttvar, self.srtt).clamp(MIN_RTO, MAX_RTO) } else { MIN_RTO };
        (base * self.backoff).min(MAX_RTO)
    }

    fn check_timeout(&mut self, now: f64) {
        let oldest = self.flight.iter().find(|f| f.live && f.chunks.iter().any(Option::is_some));
        if oldest.is_some_and(|f| (now - f.at).partial_cmp(&self.rto()) != Some(std::cmp::Ordering::Less)) {
            for f in &mut self.flight {
                f.live = false;
            }
            self.backoff = (self.backoff * 2.0).min(MAX_BACKOFF);
            self.settle();
        }
    }

    /// Rewinds a lane to `base` when no live packet in flight covers it.
    fn settle(&mut self) {
        for (i, lane) in self.send.iter_mut().enumerate() {
            let covered = self
                .flight
                .iter()
                .any(|f| f.live && f.chunks.get(i).copied().flatten().is_some_and(|(o, l)| o <= lane.base && lane.base < o.saturating_add(l)));
            if lane.cursor > lane.base && !covered {
                lane.rewind();
            }
        }
    }

    fn sample(&mut self, rtt: f64) {
        if !rtt.is_finite() || rtt < 0.0 {
            return;
        }
        if self.sampled {
            self.rttvar = 0.25f64.mul_add((self.srtt - rtt).abs(), 0.75 * self.rttvar);
            self.srtt = 0.125f64.mul_add(rtt, 0.875 * self.srtt);
        } else {
            (self.srtt, self.rttvar, self.sampled) = (rtt, rtt / 2.0, true);
        }
    }

    /// Every packet up to `ack` is now known received or lost: seqs are only accepted in order.
    fn on_ack(&mut self, now: f64, ack: u32, bits: u32) {
        let mut progressed = false;
        while let Some(f) = self.flight.front()
            && f.seq <= ack
        {
            let (seq, at, chunks) = (f.seq, f.at, f.chunks);
            self.flight.pop_front();
            let d = ack - seq;
            if d == 0 {
                self.sample(now - at);
            }
            if d == 0 || (d <= 32 && (bits >> (d - 1)) & 1 == 1) {
                for (lane, chunk) in self.send.iter_mut().zip(chunks) {
                    progressed |= chunk.is_some_and(|(o, l)| lane.acked(o, l));
                }
            }
        }
        if progressed {
            self.backoff = 1.0;
        }
        self.peer_ack = ack;
        self.settle();
    }

    /// Feeds one datagram. Malformed, foreign-session or stale datagrams change nothing.
    pub fn read(&mut self, now: f64, data: &[u8]) -> Recv {
        self.try_read(now, data).unwrap_or_else(|discard| Recv { discard, ..Recv::default() })
    }

    fn check_ack(&self, p: &Packet<'_>) -> Result<(), Discard> {
        (p.ack <= self.last_sent && p.ack >= self.peer_ack).then_some(()).ok_or(Discard::Ack)
    }

    fn try_read(&mut self, now: f64, data: &[u8]) -> Result<Recv, Discard> {
        let dg = wire::datagram(data).ok_or(Discard::Malformed)?;
        if dg.session != self.session {
            return Err(Discard::Session);
        }
        let seq = dg.seq;
        let Some((index, count)) = dg.fragment else {
            if seq <= self.peer_seq {
                return Err(Discard::Stale);
            }
            let p = wire::packet(dg.body, true).ok_or(Discard::Malformed)?;
            self.check_ack(&p)?;
            let mut r = self.apply(now, seq, &p);
            self.deliver(p.unreliable, p.nbits);
            r.status = RecvStatus::Packet;
            r.unreliable_bits = p.nbits;
            return Ok(r);
        };
        if seq < self.peer_seq || (seq == self.peer_seq && index == 0) {
            return Err(Discard::Stale);
        }
        let newer = self.slot.as_ref().is_some_and(|s| s.seq > seq);
        let joins = self.slot.as_ref().filter(|s| s.seq == seq);
        let packet = if index == 0 { Some(wire::packet(dg.body, false).ok_or(Discard::Malformed)?) } else { None };
        if let Some(p) = &packet {
            self.check_ack(p)?;
        } else if newer || (seq == self.peer_seq && joins.is_none()) || dg.body.is_empty() {
            return Err(Discard::Stale);
        }
        let body = packet.as_ref().map_or(dg.body, |p| p.unreliable);
        let store = !newer;
        if store {
            match joins {
                Some(s) => s.check(index, count, data.len(), body.len())?,
                None if body.len() > MAX_UNRELIABLE => return Err(Discard::Fragment),
                None => {}
            }
        }
        let r = packet.as_ref().map_or_else(|| Recv { status: RecvStatus::Pending, seq, ..Recv::default() }, |p| self.apply(now, seq, p));
        if !store {
            return Ok(r);
        }
        let slot = match &mut self.slot {
            Some(s) if s.seq == seq => s,
            other => other.insert(Slot::new(seq, count)),
        };
        slot.store(index, data.len(), body);
        if let Some(p) = &packet {
            slot.head = Some((p.nbits, r));
        }
        if !slot.complete() {
            return Ok(r);
        }
        let Some(slot) = self.slot.take() else { return Ok(r) };
        let Some((nbits, head)) = slot.head else { return Ok(r) };
        let bytes = usize::try_from(nbits.div_ceil(8)).unwrap_or(usize::MAX);
        if slot.stored != bytes || slot.frame.zip(slot.last_len).is_some_and(|(f, l)| l > f) {
            return Err(Discard::Fragment);
        }
        self.unreliable.clear();
        for part in slot.parts.iter().flatten() {
            self.unreliable.extend_from_slice(part);
        }
        self.unreliable_bits = Some(nbits);
        Ok(Recv { status: RecvStatus::Packet, header: r.header, unreliable_bits: nbits, ..head })
    }

    fn deliver(&mut self, bytes: &[u8], nbits: u32) {
        self.unreliable.clear();
        self.unreliable.extend_from_slice(bytes);
        self.unreliable_bits = Some(nbits);
    }

    fn apply(&mut self, now: f64, seq: u32, p: &Packet<'_>) -> Recv {
        let gap = seq - self.peer_seq;
        let dropped = (gap - 1).saturating_sub(p.choked.into());
        self.peer_bits = match (self.peer_seq, gap) {
            (0, _) | (_, 33..) => 0,
            _ => u32::try_from(((u64::from(self.peer_bits) << gap) | (1 << (gap - 1))) & u64::from(u32::MAX)).unwrap_or(0),
        };
        self.peer_seq = seq;
        if self.slot.as_ref().is_some_and(|s| s.seq < seq) {
            self.slot = None;
        }
        self.on_ack(now, p.ack, p.ack_bits);
        for c in p.chunks.clone() {
            if let Some(lane) = self.recv.get_mut(c.lane.index()) {
                lane.accept(c.offset, c.data);
            }
        }
        Recv { status: RecvStatus::Pending, header: true, seq, ack: p.ack, choked: p.choked, dropped, ..Recv::default() }
    }

    /// Copies the unreliable bytes of the last complete packet; its bit count, or `None` if there
    /// is none or `out` is short.
    pub fn copy_unreliable(&self, out: &mut [u8]) -> Option<u32> {
        let nbits = self.unreliable_bits?;
        out.get_mut(..self.unreliable.len())?.copy_from_slice(&self.unreliable);
        Some(nbits)
    }

    #[cfg(test)]
    pub(crate) fn message_bits(&self) -> Option<u32> {
        self.recv[0].next_bits()
    }

    /// Moves the next complete message record into `out` (`NET_MAX_PAYLOAD` bytes always suffice),
    /// returning its bits. `None` if there is none or `out` is short (then it is kept).
    pub fn take_message(&mut self, out: &mut [u8]) -> Option<u32> {
        let nbits = self.recv[0].next_bits()?;
        let dst = out.get_mut(..usize::try_from(nbits.div_ceil(8)).ok()?)?;
        let (_, data) = self.recv[0].pop()?;
        dst.copy_from_slice(&data);
        Some(nbits)
    }

    /// The next complete file record. A malformed one breaks the channel (`overflowed()`).
    pub fn take_file(&mut self) -> Option<FileRecord> {
        let (_, mut data) = self.recv[1].pop()?;
        let mut r = wire::Reader(&data);
        let parsed = (|| {
            let (id, flags) = (r.u32()?, r.u8()?);
            let name = r.0.get(..r.0.iter().position(|&b| b == 0)?)?.to_vec();
            Some((id, flags, name))
        })();
        let Some((id, flags, name)) = parsed else {
            self.recv[1].broken = true;
            return None;
        };
        data.drain(..FILE_HEADER + name.len());
        Some(FileRecord { id, flags, name, data })
    }

    /// Drops queued records not yet started and received records not yet taken; started ones finish.
    pub fn clear(&mut self) {
        for lane in &mut self.send {
            lane.clear();
        }
        for lane in &mut self.recv {
            lane.clear();
        }
    }

    /// Unacked or unsent reliable data.
    #[must_use]
    pub fn pending(&self) -> bool {
        self.send.iter().any(SendLane::pending)
    }

    /// The peer sent a corrupt stream or exceeded a receive cap: drop the connection.
    #[must_use]
    pub fn overflowed(&self) -> bool {
        self.recv.iter().any(|l| l.broken)
    }

    /// Received and total bytes of the incoming record in progress.
    #[must_use]
    pub fn progress(&self, lane: Lane) -> Option<(usize, usize)> {
        self.recv.get(lane.index()).and_then(RecvLane::progress)
    }

    #[cfg(test)]
    pub(crate) const fn rtt(&self) -> f64 {
        self.srtt
    }

    #[cfg(test)]
    pub(crate) fn memory(&self) -> usize {
        let slot = self.slot.as_ref().map_or(0, |s| s.stored);
        self.send.iter().map(SendLane::memory).sum::<usize>() + self.recv.iter().map(RecvLane::memory).sum::<usize>() + slot
    }

    #[cfg(test)]
    pub(crate) fn resent(&self) -> u64 {
        self.send.iter().map(|l| l.resent).sum()
    }
}

#[cfg(test)]
mod tests;
