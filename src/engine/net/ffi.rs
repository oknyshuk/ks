// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

//! The C++ face of `ks_net`, compiled into the `ks` crate: C-shaped signatures (sizes for
//! failure, out-parameters) over the crate's Rust API.

use ffi::{Discard, FileRecord, Lane, Recv, RecvStatus, Sent};

#[cxx::bridge(namespace = "ks::net")]
#[allow(unreachable_pub, unused_qualifications, let_underscore_drop, clippy::unnecessary_box_returns, reason = "cxx expansion")]
mod ffi {
    enum Lane {
        Message,
        File,
    }

    enum RecvStatus {
        Drop,
        Pending,
        Packet,
    }

    enum Discard {
        None,
        Malformed,
        Session,
        Stale,
        Fragment,
        Ack,
    }

    /// `seq` 0: nothing was written. `bytes` is the sum of `lens[..datagrams]`.
    struct Sent {
        seq: u32,
        datagrams: u32,
        bytes: u32,
        unreliable: bool,
    }

    /// `header`: this datagram applied a new packet header (`ack`, `choked`, `dropped`).
    struct Recv {
        status: RecvStatus,
        header: bool,
        seq: u32,
        ack: u32,
        choked: u8,
        dropped: u32,
        discard: Discard,
    }

    /// `valid` false: no record. An empty `name` is a message block (`EnqueueVeryLargeAsyncTransfer`).
    struct FileRecord {
        valid: bool,
        id: u32,
        flags: u8,
        name: Vec<u8>,
        data: Vec<u8>,
    }

    extern "Rust" {
        /// A net channel's packet layer, one per INetChannel, made anew by Setup.
        type Channel;
        /// `session`: the connection challenge. Loopback channels never fragment.
        fn new_channel(session: u32, loopback: bool) -> Box<Channel>;
        /// Datagram size (net_maxroutable), clamped to [576, 65507]; ignored on loopback.
        fn set_mtu(self: &mut Channel, mtu: usize);
        /// Reliable bytes per packet (net_maxfragments), also limited to fragment 0.
        fn set_reliable_budget(self: &mut Channel, bytes: usize);
        fn set_background(self: &mut Channel, on: bool);
        /// One message record of `nbits` bits. False: the send lane is full.
        fn queue_message(self: &mut Channel, data: &[u8], nbits: u32) -> bool;
        /// One file record; empty `name` = message block. False: bad name or the lane is full.
        fn queue_file(self: &mut Channel, id: u32, name: &[u8], flags: u8, data: &[u8]) -> bool;
        /// SetChoked: consumes and returns a seq without sending (0 when exhausted).
        fn choke(self: &mut Channel) -> u32;
        /// Unreliable bytes `write` can always carry at the current mtu and budget.
        fn unreliable_capacity(self: &Channel) -> usize;
        /// The `out` size `write` may need.
        fn write_capacity(self: &Channel) -> usize;
        /// The next packet, datagrams back to back in `out` with their sizes in `lens` (255
        /// entries suffice). `Sent.seq` is the seq used; 0 if `out`/`lens` are short (no change).
        fn write(self: &mut Channel, now: f64, bits: &[u8], nbits: u32, out: &mut [u8], lens: &mut [u32]) -> Sent;
        fn read(self: &mut Channel, now: f64, data: &[u8]) -> Recv;
        /// Copies the unreliable payload of the last complete packet: its nbits, -1 if none or short.
        fn copy_unreliable(self: &Channel, out: &mut [u8]) -> i64;
        /// Moves the next message record into `out` (`NET_MAX_PAYLOAD` bytes): nbits, -1 if none.
        fn take_message(self: &mut Channel, out: &mut [u8]) -> i64;
        fn take_file(self: &mut Channel) -> FileRecord;
        /// Largest incoming file (net_maxfilesize); a bigger one breaks the channel.
        fn set_file_cap(self: &mut Channel, bytes: usize);
        /// Changelevel: drops unsent records and received ones not yet taken; started ones finish.
        fn clear(self: &mut Channel);
        fn pending(self: &Channel) -> bool;
        /// The peer's stream is corrupt or over a cap: drop the connection.
        fn overflowed(self: &Channel) -> bool;
        /// Received/total bytes of the incoming record in progress.
        fn progress(self: &Channel, lane: Lane, received: &mut u64, total: &mut u64) -> bool;

        /// The send props of one receive table, for parsing entity field lists.
        type Schema;
        fn new_schema() -> Box<Schema>;
        fn add_prop(self: &mut Schema, kind: u8, flags: u32, bits: u32, length_bits: u32, element: i32) -> bool;
        fn seal(self: &mut Schema, fields: usize) -> bool;
        /// Field indices and value offsets of the field list at bits [start, end) of `data`; returns
        /// the count and narrows [start, end) to the values, or -1 when malformed.
        fn read_fields(schema: &Schema, data: &[u8], start: &mut usize, end: &mut usize, paths: &mut [u16], offsets: &mut [u32]) -> i32;
    }
}

/// One list of the variants both enums share: the conversions are exhaustive both ways.
macro_rules! mirror {
    ($ty:ident: $($v:ident),+) => {
        impl From<ks_net::$ty> for $ty {
            fn from(v: ks_net::$ty) -> Self {
                match v {
                    $(ks_net::$ty::$v => Self::$v,)+
                }
            }
        }

        impl TryFrom<$ty> for ks_net::$ty {
            type Error = ();
            fn try_from(v: $ty) -> Result<Self, ()> {
                match v {
                    $($ty::$v => Ok(Self::$v),)+
                    _ => Err(()),
                }
            }
        }
    };
}

mirror!(Lane: Message, File);
mirror!(RecvStatus: Drop, Pending, Packet);
mirror!(Discard: None, Malformed, Session, Stale, Fragment, Ack);
struct Schema(ks_net::Schema);

#[expect(clippy::unnecessary_box_returns, reason = "C++ owns it")]
fn new_schema() -> Box<Schema> {
    Box::new(Schema(ks_net::Schema::default()))
}

impl Schema {
    fn add_prop(&mut self, kind: u8, flags: u32, bits: u32, length_bits: u32, element: i32) -> bool {
        self.0.add_prop(kind, flags, bits, length_bits, element)
    }

    fn seal(&mut self, fields: usize) -> bool {
        self.0.seal(fields)
    }
}

fn read_fields(schema: &Schema, data: &[u8], start: &mut usize, end: &mut usize, paths: &mut [u16], offsets: &mut [u32]) -> i32 {
    ks_net::read_fields(&schema.0, data, start, end, paths, offsets).and_then(|n| i32::try_from(n).ok()).unwrap_or(-1)
}

struct Channel(ks_net::Channel);

fn new_channel(session: u32, loopback: bool) -> Box<Channel> {
    Box::new(Channel(ks_net::Channel::new(session, loopback)))
}

fn signed(n: Option<u32>) -> i64 {
    n.map_or(-1, i64::from)
}

impl Channel {
    fn set_mtu(&mut self, mtu: usize) {
        self.0.set_mtu(mtu);
    }

    fn set_reliable_budget(&mut self, bytes: usize) {
        self.0.set_reliable_budget(bytes);
    }

    const fn set_background(&mut self, on: bool) {
        self.0.set_background(on);
    }

    fn queue_message(&mut self, data: &[u8], nbits: u32) -> bool {
        self.0.queue_message(data, nbits)
    }

    fn queue_file(&mut self, id: u32, name: &[u8], flags: u8, data: &[u8]) -> bool {
        self.0.queue_file(id, name, flags, data)
    }

    fn choke(&mut self) -> u32 {
        self.0.choke()
    }

    fn unreliable_capacity(&self) -> usize {
        self.0.unreliable_capacity()
    }

    fn write_capacity(&self) -> usize {
        self.0.write_capacity()
    }

    fn write(&mut self, now: f64, bits: &[u8], nbits: u32, out: &mut [u8], lens: &mut [u32]) -> Sent {
        let s = self.0.write(now, bits, nbits, out, lens);
        Sent { seq: s.seq, datagrams: s.datagrams, bytes: s.bytes, unreliable: s.unreliable }
    }

    fn read(&mut self, now: f64, data: &[u8]) -> Recv {
        let r = self.0.read(now, data);
        Recv { status: r.status.into(), header: r.header, seq: r.seq, ack: r.ack, choked: r.choked, dropped: r.dropped, discard: r.discard.into() }
    }

    fn copy_unreliable(&self, out: &mut [u8]) -> i64 {
        signed(self.0.copy_unreliable(out))
    }

    fn take_message(&mut self, out: &mut [u8]) -> i64 {
        signed(self.0.take_message(out))
    }

    fn set_file_cap(&mut self, bytes: usize) {
        self.0.set_file_cap(bytes);
    }

    fn take_file(&mut self) -> FileRecord {
        self.0.take_file().map_or(FileRecord { valid: false, id: 0, flags: 0, name: Vec::new(), data: Vec::new() }, |f| FileRecord {
            valid: true,
            id: f.id,
            flags: f.flags,
            name: f.name,
            data: f.data,
        })
    }

    fn clear(&mut self) {
        self.0.clear();
    }

    fn pending(&self) -> bool {
        self.0.pending()
    }

    fn overflowed(&self) -> bool {
        self.0.overflowed()
    }

    fn progress(&self, lane: Lane, received: &mut u64, total: &mut u64) -> bool {
        let Some((r, t)) = ks_net::Lane::try_from(lane).ok().and_then(|lane| self.0.progress(lane)) else { return false };
        (*received, *total) = (r as u64, t as u64);
        true
    }
}
