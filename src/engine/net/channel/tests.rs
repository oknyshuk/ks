// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

#![expect(
    clippy::cast_possible_truncation,
    clippy::cast_precision_loss,
    clippy::many_single_char_names,
    clippy::suboptimal_flops,
    clippy::while_float,
    reason = "test code"
)]

use super::wire::{FRAGMENT_HEADER, put_varint};
use super::*;

struct Rng(u64);

impl Rng {
    fn next(&mut self) -> u64 {
        self.0 = self.0.wrapping_add(0x9e37_79b9_7f4a_7c15);
        let mut z = self.0;
        z = (z ^ (z >> 30)).wrapping_mul(0xbf58_476d_1ce4_e5b9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94d0_49bb_1331_11eb);
        z ^ (z >> 31)
    }

    fn below(&mut self, n: u64) -> u64 {
        if n == 0 { 0 } else { self.next() % n }
    }

    fn chance(&mut self, p: f64) -> bool {
        ((self.next() >> 11) as f64) / ((1u64 << 53) as f64) < p
    }

    fn bytes(&mut self, n: usize) -> Vec<u8> {
        (0..n).map(|_| self.next() as u8).collect()
    }
}

/// Record `id` of a lane: the id in the first 8 bytes, then seeded filler; `nbits` ≥ 64.
fn message(id: u64, max_bits: u64) -> (Vec<u8>, u32) {
    let mut rng = Rng(id ^ 0x5eed);
    let nbits = 64 + rng.below(max_bits.saturating_sub(64).max(1));
    let mut data = id.to_le_bytes().to_vec();
    data.extend(rng.bytes(nbits.div_ceil(8) as usize - 8));
    if let Some(last) = data.last_mut() {
        *last &= tail_mask(nbits);
    }
    (data, nbits as u32)
}

fn file(id: u64, max: usize) -> (Vec<u8>, Vec<u8>) {
    let mut rng = Rng(id ^ 0xf11e);
    let len = rng.below(max as u64) as usize;
    (format!("f{id}.dat").into_bytes(), rng.bytes(len))
}

fn unreliable(counter: u64, len: usize) -> Vec<u8> {
    let mut data = counter.to_le_bytes().to_vec();
    data.extend(Rng(counter).bytes(len.saturating_sub(8)));
    data
}

#[derive(Clone, Copy, Default)]
struct Link {
    loss: f64,
    dup: f64,
    jitter: f64,
    delay: f64,
    /// Drops every fragment with an index ≥ this.
    cut: Option<u8>,
    silent: bool,
}

struct Peer {
    ch: Channel,
    out: Vec<u8>,
    lens: Vec<u32>,
    queued: [u64; 2],
    expect: [u64; 2],
    counter: u64,
    last_seen: u64,
    packets: u64,
    max_msg_bits: u64,
    max_file: usize,
    gaps: bool,
}

impl Peer {
    fn new(session: u32) -> Self {
        let ch = Channel::new(session, false);
        Self {
            out: vec![0; ch.write_capacity().max(MAX_FRAGMENTS * MAX_MTU)],
            ch,
            lens: vec![0; MAX_FRAGMENTS],
            queued: [0; 2],
            expect: [0; 2],
            counter: 0,
            last_seen: 0,
            packets: 0,
            max_msg_bits: 8000,
            max_file: 20_000,
            gaps: false,
        }
    }

    fn queue_message(&mut self) -> bool {
        let (data, nbits) = message(self.queued[0], self.max_msg_bits);
        let ok = self.ch.queue_message(&data, nbits);
        self.queued[0] += u64::from(ok);
        ok
    }

    fn queue_file(&mut self) -> bool {
        let (name, data) = file(self.queued[1], self.max_file);
        let ok = self.ch.queue_file(self.queued[1] as u32, &name, 7, &data);
        self.queued[1] += u64::from(ok);
        ok
    }

    fn drain(&mut self) {
        let mut buf = vec![0; NET_MAX_PAYLOAD];
        while let Some(bits) = self.ch.message_bits() {
            assert_eq!(self.ch.take_message(&mut buf[..1]), None, "short buffers keep the record");
            let nbits = self.ch.take_message(&mut buf).unwrap();
            assert_eq!(bits, nbits);
            let id = u64::from_le_bytes(buf[..8].try_into().unwrap());
            let (want, want_bits) = message(id, self.max_msg_bits);
            assert_eq!((&buf[..want.len()], nbits), (want.as_slice(), want_bits), "message {id}");
            if self.gaps {
                assert!(id >= self.expect[0]);
            } else {
                assert_eq!(id, self.expect[0], "messages in order, once");
            }
            self.expect[0] = id + 1;
        }
        while let Some(f) = self.ch.take_file() {
            let id = u64::from(f.id);
            let (name, data) = file(id, self.max_file);
            assert_eq!((f.name, f.flags), (name, 7));
            assert!(f.data == data, "file {id}");
            if self.gaps {
                assert!(id >= self.expect[1]);
            } else {
                assert_eq!(id, self.expect[1], "files in order, once");
            }
            self.expect[1] = id + 1;
        }
    }

    fn receive(&mut self, now: f64, dgram: &[u8]) -> Recv {
        let r = self.ch.read(now, dgram);
        if r.status != RecvStatus::Drop {
            self.drain();
        }
        if r.status == RecvStatus::Packet {
            self.packets += 1;
            let mut buf = vec![0; MAX_UNRELIABLE];
            let nbits = self.ch.copy_unreliable(&mut buf).unwrap();
            assert_eq!(nbits, r.unreliable_bits);
            if nbits >= 64 {
                let len = nbits as usize / 8;
                let counter = u64::from_le_bytes(buf[..8].try_into().unwrap());
                assert!(counter > self.last_seen, "unreliable never older than the last");
                assert_eq!(&buf[..len], unreliable(counter, len).as_slice());
                self.last_seen = counter;
            }
        }
        assert!(!self.ch.overflowed());
        assert!(self.ch.memory() <= 2 * (MESSAGE_CAP + FILE_CAP) + 2 * MAX_UNRELIABLE, "bounded memory");
        r
    }
}

struct Sim {
    rng: Rng,
    now: f64,
    order: u64,
    peers: [Peer; 2],
    links: [Link; 2],
    wires: [Vec<(f64, u64, Vec<u8>)>; 2],
    mtu: [usize; 2],
    sent: [Vec<Sent>; 2],
    recvs: [Vec<Recv>; 2],
}

impl Sim {
    fn new(seed: u64, link: Link) -> Self {
        Self {
            rng: Rng(seed),
            now: 0.0,
            order: 0,
            peers: [Peer::new(seed as u32), Peer::new(seed as u32)],
            links: [link; 2],
            wires: [Vec::new(), Vec::new()],
            mtu: [DEFAULT_MTU; 2],
            sent: [Vec::new(), Vec::new()],
            recvs: [Vec::new(), Vec::new()],
        }
    }

    fn send(&mut self, i: usize, unrel: usize) -> Sent {
        let p = &mut self.peers[i];
        p.ch.set_mtu(self.mtu[i]);
        p.counter += 1;
        let bits = if unrel >= 8 { unreliable(p.counter, unrel) } else { Vec::new() };
        let s = p.ch.write(self.now, &bits, (bits.len() * 8) as u32, &mut p.out, &mut p.lens);
        assert_ne!(s.seq, 0);
        assert!(s.unreliable);
        let link = self.links[i];
        let mut at = 0;
        for &len in &p.lens[..s.datagrams as usize] {
            let d = p.out[at..at + len as usize].to_vec();
            at += len as usize;
            assert!(d.len() <= self.mtu[i]);
            if link.silent || self.rng.chance(link.loss) || link.cut.is_some_and(|c| s.datagrams > 1 && d[9] >= c) {
                continue;
            }
            for _ in 0..=usize::from(self.rng.chance(link.dup)) {
                let t = self.now + link.delay + link.jitter * (self.rng.below(1000) as f64 / 1000.0);
                self.order += 1;
                self.wires[i].push((t, self.order, d.clone()));
            }
        }
        assert_eq!(at, s.bytes as usize);
        self.sent[i].push(s);
        s
    }

    fn deliver(&mut self) {
        for i in 0..2 {
            let mut due: Vec<_> = Vec::new();
            self.wires[i].retain(|w| {
                if w.0 <= self.now {
                    due.push(w.clone());
                    false
                } else {
                    true
                }
            });
            due.sort_by(|a, b| a.0.total_cmp(&b.0).then(a.1.cmp(&b.1)));
            for (_, _, d) in due {
                let r = self.peers[1 - i].receive(self.now, &d);
                self.recvs[1 - i].push(r);
            }
        }
    }

    /// Both sides send every `tick` seconds for `secs`; `each` runs before every tick.
    fn run(&mut self, secs: f64, tick: f64, mut each: impl FnMut(&mut Self) -> [Option<usize>; 2]) {
        let end = self.now + secs;
        let mut next = self.now;
        while self.now < end {
            if self.now >= next {
                let plan = each(self);
                for (i, unrel) in plan.into_iter().enumerate() {
                    match unrel {
                        Some(n) => {
                            self.send(i, n);
                        }
                        None => {
                            self.peers[i].ch.choke();
                        }
                    }
                }
                next += tick;
            }
            self.deliver();
            self.now += 0.001;
        }
    }

    fn done(&self) -> bool {
        self.peers.iter().zip(self.peers.iter().rev()).all(|(a, b)| b.expect == a.queued && !a.ch.pending())
    }

    fn settle(&mut self, secs: f64) {
        self.run(secs, 0.016, |_| [Some(0), Some(0)]);
        assert!(self.done(), "all reliable data delivered: {:?} {:?}", self.peers[1].expect, self.peers[0].queued);
    }
}

fn traffic(s: &mut Sim, big: bool) -> [Option<usize>; 2] {
    let mut plan = [Some(0); 2];
    for (i, slot) in plan.iter_mut().enumerate() {
        if s.rng.chance(0.3) {
            s.peers[i].queue_message();
        }
        if s.rng.chance(0.02) {
            s.peers[i].queue_file();
        }
        let n = if big && s.rng.chance(0.3) { s.rng.below(8000) as usize } else { s.rng.below(300) as usize };
        *slot = if s.rng.chance(0.1) { None } else { Some(n) };
    }
    plan
}

#[test]
fn lossy_links_deliver_every_record_once_in_order() {
    for seed in 0..24u64 {
        let mut rng = Rng(seed);
        let link = Link {
            loss: [0.0, 0.01, 0.05, 0.2][seed as usize % 4],
            dup: rng.below(20) as f64 / 100.0,
            jitter: rng.below(40) as f64 / 1000.0,
            delay: rng.below(30) as f64 / 1000.0,
            ..Link::default()
        };
        let mut s = Sim::new(seed, link);
        s.mtu = [MIN_MTU + rng.below(900) as usize, MIN_MTU + rng.below(900) as usize];
        s.run(3.0, 0.016, |s| traffic(s, true));
        s.links = [Link { delay: link.delay, ..Link::default() }; 2];
        s.settle(10.0);
        let delivered = s.peers[1].packets as f64 / s.sent[0].len() as f64;
        assert!(link.loss > 0.1 || delivered > 0.5, "seed {seed}: {delivered}");
        assert!(s.peers[1].queued[0] > 10);
    }
}

#[test]
fn clean_link_is_exact() {
    let mut s = Sim::new(1, Link { delay: 0.005, ..Link::default() });
    s.run(2.0, 0.016, |s| traffic(s, true));
    s.settle(1.0);
    for i in 0..2 {
        assert_eq!(s.peers[i].ch.resent(), 0, "no retransmits without loss");
        assert!(s.recvs[i].iter().all(|r| r.status != RecvStatus::Drop && r.dropped == 0));
    }
    assert!(s.peers[0].ch.rtt() > 0.0 && s.peers[0].ch.rtt() < 0.05);
}

#[test]
fn choke_gaps_are_not_drops_or_losses() {
    let mut s = Sim::new(2, Link { delay: 0.002, ..Link::default() });
    let mut burst = 0u64;
    s.run(3.0, 0.008, |s| {
        s.peers[0].queue_message();
        if burst == 0 && s.rng.chance(0.2) {
            burst = s.rng.below(16);
        }
        let a = if burst > 0 {
            burst -= 1;
            None
        } else {
            Some(100)
        };
        [a, Some(0)]
    });
    s.settle(1.0);
    assert_eq!(s.peers[0].ch.resent(), 0, "no spurious fast retransmit");
    let r = &s.recvs[1];
    assert!(r.iter().all(|r| r.dropped == 0));
    assert!(r.iter().any(|r| r.choked > 5));
}

#[test]
fn drops_are_counted_without_choke() {
    let mut a = Peer::new(9);
    let mut b = Peer::new(9);
    let mut dgrams = Vec::new();
    for i in 0..6 {
        if i == 2 {
            a.ch.choke();
            continue;
        }
        let s = a.ch.write(0.0, &[], 0, &mut a.out, &mut a.lens);
        dgrams.push(a.out[..s.bytes as usize].to_vec());
    }
    let r: Vec<_> = [0, 2, 4].iter().map(|&i| b.receive(0.0, &dgrams[i])).collect();
    assert_eq!(r.iter().map(|r| (r.seq, r.choked, r.dropped)).collect::<Vec<_>>(), [(1, 0, 0), (4, 1, 1), (6, 0, 1)]);
    assert_eq!(b.receive(0.0, &dgrams[1]).discard, Discard::Stale);
}

#[test]
fn reliable_data_rides_fragment_zero() {
    let mut s = Sim::new(3, Link { delay: 0.002, cut: Some(3), ..Link::default() });
    s.mtu = [600, 600];
    s.run(2.0, 0.016, |s| {
        s.peers[0].queue_message();
        [Some(5000), Some(0)]
    });
    s.settle(1.0);
    assert_eq!(s.peers[0].ch.resent(), 0, "losing the snapshot tail costs no reliable data");
    assert!(s.sent[0].iter().take(100).all(|x| x.datagrams > 3));
    let r = &s.recvs[1];
    assert!(r.iter().filter(|r| r.header).all(|r| r.status == RecvStatus::Pending || r.unreliable_bits < 600 * 8));
    assert_eq!(s.peers[1].last_seen, 0, "incomplete snapshots are never delivered");
}

#[test]
fn fragments_reorder_duplicate_and_supersede() {
    let mut a = Peer::new(4);
    let mut b = Peer::new(4);
    a.ch.set_mtu(MIN_MTU);
    a.queue_message();
    let mut packets = Vec::new();
    for _ in 0..3 {
        a.counter += 1;
        let u = unreliable(a.counter, 3000);
        let s = a.ch.write(0.0, &u, 24_000, &mut a.out, &mut a.lens);
        let mut at = 0;
        let frags: Vec<Vec<u8>> = a.lens[..s.datagrams as usize]
            .iter()
            .map(|&l| {
                at += l as usize;
                a.out[at - l as usize..at].to_vec()
            })
            .collect();
        packets.push(frags);
    }
    let p = &packets;
    assert_eq!(b.receive(0.0, &p[0][2]).status, RecvStatus::Pending);
    assert_eq!(b.receive(0.0, &p[0][2]).discard, Discard::Fragment, "duplicate fragment");
    let r = b.receive(0.0, &p[0][0]);
    assert!(r.header && r.status == RecvStatus::Pending);
    assert_eq!(b.expect[0], 1, "reliable applied from fragment 0");
    assert_eq!(b.receive(0.0, &p[0][0]).discard, Discard::Stale);
    assert_eq!(b.receive(0.0, &p[1][3]).status, RecvStatus::Pending, "newer fragment replaces the slot");
    assert_eq!(b.receive(0.0, &p[0][1]).discard, Discard::Stale, "superseded seq");
    for f in p[1].iter().rev() {
        b.receive(0.0, f);
    }
    assert_eq!(b.packets, 1);
    assert_eq!(b.last_seen, 2);
    for f in &p[2][1..] {
        assert_eq!(b.receive(0.0, f).status, RecvStatus::Pending);
    }
    let r = b.receive(0.0, &p[2][0]);
    assert!(r.header && r.status == RecvStatus::Packet && r.seq == 3);
    assert_eq!(b.last_seen, 3);
}

#[test]
fn clear_mid_transfer_keeps_streams_intact() {
    for seed in 0..6u64 {
        let mut s = Sim::new(10 + seed, Link { loss: 0.05, delay: 0.005, jitter: 0.01, ..Link::default() });
        for p in &mut s.peers {
            p.max_file = 300_000;
            p.max_msg_bits = 100_000;
            p.gaps = true;
        }
        s.run(1.0, 0.016, |s| traffic(s, false));
        for p in &mut s.peers {
            for _ in 0..3 {
                p.queue_file();
            }
        }
        s.run(0.2, 0.016, |s| traffic(s, false));
        let target = seed as usize % 3;
        for p in s.peers.iter_mut().filter(|_| target != 2).take(1 + usize::from(target == 1)) {
            p.ch.clear();
        }
        if target == 2 {
            s.peers[1].ch.clear();
        }
        let after = s.peers.each_ref().map(|p| p.queued);
        for p in &mut s.peers {
            assert!(p.queue_message() && p.queue_file());
        }
        s.run(1.0, 0.016, |s| traffic(s, false));
        s.links = [Link { delay: 0.005, ..Link::default() }; 2];
        s.run(40.0, 0.016, |_| [Some(0), Some(0)]);
        for i in 0..2 {
            let (tx, rx) = (&s.peers[i], &s.peers[1 - i]);
            assert!(!tx.ch.pending(), "seed {seed} {:?}", tx.ch.send.each_ref().map(|l| (l.base, l.cursor, l.end())));
            assert_eq!(rx.expect, tx.queued, "seed {seed}: the last records always arrive");
            assert!(after[i][0] < tx.queued[0] && after[i][1] < tx.queued[1]);
        }
    }
}

#[test]
fn old_session_datagrams_are_dropped() {
    let mut s = Sim::new(5, Link::default());
    s.run(0.5, 0.016, |s| traffic(s, false));
    let old: Vec<_> = s.wires[0].iter().map(|w| w.2.clone()).collect();
    let mut stale = Vec::new();
    let mut p = Peer::new(5);
    for _ in 0..50 {
        p.queue_message();
        let n = p.ch.write(0.0, &[], 0, &mut p.out, &mut p.lens).bytes as usize;
        stale.push(p.out[..n].to_vec());
    }
    let mut fresh = Sim::new(6, Link::default());
    for d in old.iter().chain(&stale) {
        assert_eq!(fresh.peers[1].receive(0.0, d).discard, Discard::Session);
    }
    fresh.run(0.5, 0.016, |s| traffic(s, false));
    fresh.settle(1.0);
}

#[test]
fn silent_peer_bounded_retransmits_then_recovery() {
    let mut s = Sim::new(7, Link { delay: 0.002, ..Link::default() });
    s.run(0.3, 0.016, |s| traffic(s, false));
    s.links[1].silent = true;
    for _ in 0..20 {
        s.peers[0].queue_message();
    }
    let before = s.peers[0].ch.resent();
    let queued = s.peers[0].ch.send[0].end() - s.peers[0].ch.send[0].base;
    s.run(2.0, 0.016, |_| [Some(0), Some(0)]);
    let resent = s.peers[0].ch.resent() - before;
    assert!(resent > 0 && resent <= 8 * queued, "{resent} vs {queued}");
    s.links[1].silent = false;
    s.settle(3.0);
}

#[test]
fn send_caps_overflow_and_receivers_stay_bounded() {
    let mut p = Peer::new(1);
    p.max_msg_bits = MAX_MESSAGE_BITS;
    while p.queue_message() {}
    assert!(!p.ch.overflowed(), "a full send lane refuses records but keeps the connection");
    assert!(p.ch.send[0].memory() <= MESSAGE_CAP + 8 * (1 << 16));
    let mut q = Channel::new(1, false);
    assert!(!q.queue_message(&[0; 4], 33), "short data");
    assert!(!q.overflowed());
    let mut q = Channel::new(1, false);
    assert!(!q.queue_message(&vec![0; NET_MAX_PAYLOAD + 1], (NET_MAX_PAYLOAD as u32 + 1) * 8));
    assert!(!q.queue_file(1, b"a\0b", 0, &[]));
    assert!(!q.queue_file(1, &[b'a'; 256], 0, &[]));
    let mut q = Channel::new(1, false);
    assert!(q.queue_file(1, b"big", 0, &vec![1; FILE_CAP - 100]));
    assert!(!q.queue_file(2, b"more", 0, &[1; 200]));
    let mut q = Channel::new(1, false);
    for _ in 0..1 << 16 {
        assert!(q.queue_message(&[1], 1));
    }
    assert!(!q.queue_message(&[1], 1), "record count cap");
}

#[test]
fn record_and_payload_bit_lengths() {
    let mut a = Peer::new(3);
    let mut b = Peer::new(3);
    let lens = [1u32, 7, 8, 9, 15, 16, 17, 63, 64, 65];
    for &n in &lens {
        assert!(a.ch.queue_message(&[0xff; 16], n));
    }
    for &n in &[0u32, 1, 7, 8, 9] {
        let s = a.ch.write(0.0, &[0xff; 2], n, &mut a.out, &mut a.lens);
        let r = b.ch.read(0.0, &a.out[..s.bytes as usize]);
        assert_eq!((r.status, r.unreliable_bits), (RecvStatus::Packet, n));
        let mut buf = [0u8; 4];
        assert_eq!(b.ch.copy_unreliable(&mut buf), Some(n));
        assert_eq!(u32::from_le_bytes(buf), (1u32 << n) - 1, "trailing bits are zero");
    }
    for &n in &lens {
        let mut buf = [0u8; 16];
        assert_eq!(b.ch.take_message(&mut buf), Some(n));
        let ones = u128::MAX >> (128 - n);
        assert_eq!(u128::from_le_bytes(buf), ones);
    }
    assert_eq!(b.ch.take_message(&mut [0; 16]), None);
    assert!(a.ch.queue_message(&[], 0));
}

#[test]
fn file_progress_fairness_and_background() {
    for background in [false, true] {
        let mut s = Sim::new(8, Link { delay: 0.002, ..Link::default() });
        s.peers[0].ch.set_background(background);
        s.peers[0].ch.set_reliable_budget(4000);
        s.mtu = [1400; 2];
        let data = vec![7u8; 200_000];
        assert!(s.peers[0].ch.queue_file(0, b"f0.dat", 7, &data));
        s.peers[0].queued[1] = 1;
        s.peers[0].max_msg_bits = 30_000;
        s.peers[1].max_msg_bits = 30_000;
        let mut progress = Vec::new();
        s.run(1.0, 0.016, |s| {
            for _ in 0..4 {
                s.peers[0].queue_message();
            }
            if let Some(p) = s.peers[1].ch.progress(Lane::File) {
                progress.push(p);
            }
            [Some(0), Some(0)]
        });
        assert!(progress.windows(2).all(|w| w[0].0 <= w[1].0 && w[0].1 == w[1].1 && w[0].1 == 200_000 + 6 + 6));
        let room = s.peers[0].ch.reliable_room();
        let ticks = progress.len();
        let got = progress.last().map_or(0, |p| p.0);
        let share = got as f64 / (ticks * room) as f64;
        if background {
            assert!((0.12..0.26).contains(&share), "{share}");
        } else {
            assert!(share > 0.24, "file lane keeps a quarter: {share}");
        }
        assert!(got > 0);
    }
    // all budget to the file lane when it's alone
    let mut s = Sim::new(8, Link { delay: 0.002, ..Link::default() });
    s.peers[0].max_file = 100_000;
    s.peers[1].max_file = 100_000;
    s.peers[0].queue_file();
    s.settle(1.0);
    assert!(s.peers[1].ch.progress(Lane::File).is_none());
}

#[test]
fn mtu_changes_and_loopback() {
    let mut s = Sim::new(11, Link { loss: 0.02, delay: 0.003, ..Link::default() });
    s.mtu = [1400, 576];
    let mut t = 0;
    s.run(3.0, 0.016, |s| {
        t += 1;
        if t % 20 == 0 {
            s.mtu[0] = MIN_MTU + s.rng.below(1000) as usize;
        }
        traffic(s, true)
    });
    s.links = [Link::default(); 2];
    s.settle(5.0);

    let mut a = Channel::new(1, true);
    let mut b = Channel::new(1, true);
    a.set_mtu(600);
    let big = vec![0x5a; MAX_UNRELIABLE];
    assert!(a.queue_message(&big, (big.len() * 8) as u32));
    let mut out = vec![0; a.write_capacity()];
    let mut lens = [0; 1];
    let overhead = DATAGRAM_HEADER + PACKET_HEADER + 1 + 2 * CHUNK_HEADER + 5;
    for payload in [&big[..], &big[..1000], &[]] {
        let sent = a.write(0.0, payload, (payload.len() * 8) as u32, &mut out, &mut lens);
        assert_eq!(sent.datagrams, 1);
        assert!(sent.unreliable);
        assert!(sent.bytes as usize <= NET_MAX_PAYLOAD + overhead, "loopback datagram bounded");
        let r = b.read(0.0, &out[..sent.bytes as usize]);
        assert_eq!((r.status, r.unreliable_bits), (RecvStatus::Packet, (payload.len() * 8) as u32));
    }
    assert_eq!(b.message_bits(), Some((big.len() * 8) as u32));
}

#[test]
fn write_fails_cleanly_and_ack_only_packets() {
    let mut a = Channel::new(1, false);
    let mut b = Channel::new(1, false);
    a.queue_message(&[1; 10], 80);
    let mut lens = [0; 255];
    let s = a.write(0.0, &[], 0, &mut [0; 10], &mut lens);
    assert_eq!(s, Sent::default());
    assert_eq!(a.write(0.0, &[1; 3000], 24_000, &mut [0; 8000], &mut [0; 1]), Sent::default());
    let mut out = vec![0; a.write_capacity()];
    let s = a.write(0.0, &[], 0, &mut out, &mut lens);
    assert_eq!(s.seq, 1, "a failed write consumes no seq");
    assert_eq!(b.read(0.0, &out[..s.bytes as usize]).status, RecvStatus::Packet);
    let s = b.write(0.01, &[], 0, &mut out, &mut lens);
    assert_eq!(s.bytes as usize, DATAGRAM_HEADER + PACKET_HEADER + 2, "ack only");
    let r = a.read(0.01, &out[..s.bytes as usize]);
    assert_eq!((r.ack, r.unreliable_bits), (1, 0));
    assert!(!a.pending());
    let s = a.write(0.0, &[0; 10], 81, &mut out, &mut lens);
    assert!(!s.unreliable, "nbits beyond the data");
    let mut small = Channel::new(1, false);
    small.set_mtu(MIN_MTU);
    let big = vec![0; MAX_UNRELIABLE];
    let s = small.write(0.0, &big, (big.len() * 8) as u32, &mut vec![0; 1 << 20], &mut lens);
    assert!(s.seq != 0 && !s.unreliable && s.datagrams == 1, "too many fragments: payload left out");
}

fn header(seq: u32, session: u32, frag: &[u8]) -> Vec<u8> {
    let mut d = seq.to_le_bytes().to_vec();
    d.extend(session.to_le_bytes());
    d.extend(frag);
    d
}

fn body(ack: u32, chunks: &[(u8, u64, &[u8])], nbits: u32, tail: &[u8]) -> Vec<u8> {
    let mut d = ack.to_le_bytes().to_vec();
    d.extend(0u32.to_le_bytes());
    d.push(0);
    put_varint(&mut d, chunks.len() as u64);
    for (lane, off, data) in chunks {
        d.push(*lane);
        put_varint(&mut d, *off);
        put_varint(&mut d, data.len() as u64);
        d.extend(*data);
    }
    put_varint(&mut d, nbits.into());
    d.extend(tail);
    d
}

#[test]
fn rejects_each_malformed_field() {
    let ok = [header(1, 1, &[0]), body(0, &[(0, 0, &[8, 0xff])], 8, &[1])].concat();
    assert_eq!(Channel::new(1, false).read(0.0, &ok).status, RecvStatus::Packet);
    let cases: Vec<(&str, Vec<u8>)> = vec![
        ("short", ok[..8].to_vec()),
        ("seq 0", [header(0, 1, &[0]), body(0, &[], 0, &[])].concat()),
        ("negative seq", [header(0x8000_0000, 1, &[0]), body(0, &[], 0, &[])].concat()),
        ("count 1", [header(1, 1, &[1, 0]), body(0, &[], 0, &[])].concat()),
        ("index ≥ count", [header(1, 1, &[2, 2]), body(0, &[], 10, &[1])].concat()),
        ("no index", header(1, 1, &[2])),
        ("truncated header", [header(1, 1, &[0]), vec![0; 8]].concat()),
        ("lane", [header(1, 1, &[0]), body(0, &[(2, 0, &[1])], 0, &[])].concat()),
        ("empty chunk", [header(1, 1, &[0]), body(0, &[(0, 0, &[])], 0, &[])].concat()),
        ("offset overflow", [header(1, 1, &[0]), body(0, &[(0, u64::MAX, &[1])], 0, &[])].concat()),
        ("trailing", [header(1, 1, &[0]), body(0, &[], 8, &[1, 2])].concat()),
        ("short payload", [header(1, 1, &[0]), body(0, &[], 9, &[1])].concat()),
        ("nbits too big", [header(1, 1, &[0]), body(0, &[], (MAX_UNRELIABLE as u32 + 1) * 8, &[])].concat()),
        ("fragment 0 holding all", [header(1, 1, &[2, 0]), body(0, &[], 8, &[1])].concat()),
    ];
    for (name, d) in cases {
        let r = Channel::new(1, false).read(0.0, &d);
        assert_eq!((r.status, r.discard), (RecvStatus::Drop, Discard::Malformed), "{name}");
    }
    let mut c = Channel::new(1, false);
    let mut d = [header(1, 1, &[0]), body(0, &[], 0, &[])].concat();
    d.truncate(d.len() - 1);
    d.extend([0x80, 0x80, 0x80, 0x80, 0x10]);
    assert_eq!(c.read(0.0, &d).discard, Discard::Malformed, "u32 varint overflow");
    let mut d = [header(1, 1, &[0]), 0u32.to_le_bytes().to_vec(), vec![0; 5]].concat();
    d.extend([5]);
    assert_eq!(c.read(0.0, &d).discard, Discard::Malformed, "nrel beyond remaining");
    let mut d = [header(1, 1, &[0]), vec![0; 9], vec![1, 0]].concat();
    d.extend([0x80; 10]);
    d.extend([0x01, 1, 1]);
    assert_eq!(c.read(0.0, &d).discard, Discard::Malformed, "u64 varint too long");
    assert_eq!(c.read(0.0, &[header(1, 2, &[0]), body(0, &[], 0, &[])].concat()).discard, Discard::Session);
    assert_eq!(c.read(0.0, &[header(1, 1, &[0]), body(1, &[], 0, &[])].concat()).discard, Discard::Ack, "ack beyond sent");
    assert_eq!(c.read(0.0, &[header(1, 1, &[0]), body(0, &[], 0, &[])].concat()).status, RecvStatus::Packet);
    assert_eq!(c.read(0.0, &[header(1, 1, &[0]), body(0, &[], 0, &[])].concat()).discard, Discard::Stale);
}

#[test]
fn fragment_consistency_rules() {
    let frag = |seq: u32, index: u8, count: u8, len: usize| [header(seq, 1, &[count, index]), vec![9; len]].concat();
    let head = |seq: u32, count: u8, nbits: u32, slice: usize| [header(seq, 1, &[count, 0]), body(0, &[], nbits, &vec![9; slice])].concat();
    let mut c = Channel::new(1, false);
    assert_eq!(c.read(0.0, &frag(1, 1, 3, 100)).status, RecvStatus::Pending);
    assert_eq!(c.read(0.0, &frag(1, 1, 3, 100)).discard, Discard::Fragment, "duplicate");
    assert_eq!(c.read(0.0, &frag(1, 2, 4, 50)).discard, Discard::Fragment, "count changed");
    assert_eq!(c.read(0.0, &frag(1, 2, 3, 200)).discard, Discard::Fragment, "last longer than the frame");
    assert_eq!(c.read(0.0, &frag(1, 2, 3, 0)).discard, Discard::Stale, "empty fragment");
    let h = head(1, 3, 8 * 238, 88);
    assert_eq!(h.len(), FRAGMENT_HEADER + 100, "test frame");
    let wrong = head(1, 3, 8 * 238, 10);
    assert_eq!(c.read(0.0, &wrong).discard, Discard::Fragment, "frame mismatch");
    assert_eq!(c.read(0.0, &h).status, RecvStatus::Pending);
    let r = c.read(0.0, &frag(1, 2, 3, 50));
    assert_eq!((r.status, r.unreliable_bits, r.header), (RecvStatus::Packet, 1904, false));
    let mut buf = vec![0; 300];
    assert_eq!(c.copy_unreliable(&mut buf), Some(1904));
    assert!(c.copy_unreliable(&mut buf[..10]).is_none());

    let mut c = Channel::new(1, false);
    c.read(0.0, &head(1, 2, 8 * 1000, 10));
    assert_eq!(c.read(0.0, &frag(1, 1, 2, 5)).discard, Discard::Fragment, "sizes don't add up");
    let mut c = Channel::new(1, false);
    assert_eq!(c.read(0.0, &frag(1, 1, 2, MAX_UNRELIABLE + 1)).discard, Discard::Fragment, "reassembly cap");
}

#[test]
fn corrupt_streams_break_the_channel() {
    let cases: [&[(u8, u64, &[u8])]; 4] =
        [&[(0, 0, &[0])], &[(0, 0, &[0xff, 0xff, 0xff, 0xff, 0x7f])], &[(1, 0, &[9, 0, 0])], &[(0, 0, &[0x80, 0x80, 0x80, 0x80, 0x80, 0x80])]];
    for chunks in cases {
        let mut c = Channel::new(1, false);
        c.read(0.0, &[header(1, 1, &[0]), body(0, chunks, 0, &[])].concat());
        assert!(c.overflowed());
    }
    let mut c = Channel::new(1, false);
    c.read(0.0, &[header(1, 1, &[0]), body(0, &[(1, 0, &[24, 1, 0, 0])], 0, &[])].concat());
    assert!(c.take_file().is_none() && c.overflowed(), "file record without a name");
}

#[test]
fn go_back_n_ignores_chunks_ahead() {
    let mut c = Channel::new(1, false);
    c.read(0.0, &[header(1, 1, &[0]), body(0, &[(0, 2, &[0xaa])], 0, &[])].concat());
    c.read(0.0, &[header(2, 1, &[0]), body(0, &[(0, 0, &[16, 0x11])], 0, &[])].concat());
    assert_eq!(c.message_bits(), None);
    c.read(0.0, &[header(3, 1, &[0]), body(0, &[(0, 1, &[0x11, 0x22]), (0, 0, &[16, 0x11, 0x22])], 0, &[])].concat());
    let mut buf = [0; 2];
    assert_eq!(c.take_message(&mut buf), Some(16));
    assert_eq!(buf, [0x11, 0x22]);
    assert_eq!(c.message_bits(), None, "overlap delivered once");
}

#[test]
fn varints_roundtrip_at_the_bounds() {
    for v in [0, 1, 127, 128, 16_383, 16_384, u64::from(u32::MAX), u64::MAX >> 1, u64::MAX] {
        let mut d = Vec::new();
        put_varint(&mut d, v);
        assert_eq!(wire::Reader(&d).varint(64), Some(v));
        assert_eq!(wire::Reader(&d).varint(32), u32::try_from(v).is_ok().then_some(v));
        assert_eq!(wire::Reader(&d[..d.len() - 1]).varint(64), None);
    }
    assert_eq!(wire::Reader(&[0x80, 0x80, 0x80, 0x80, 0x0f]).varint(32), Some(0xf << 28));
    assert_eq!(wire::Reader(&[0xff; 9].iter().copied().chain([0x02]).collect::<Vec<_>>()).varint(64), None);
}

#[test]
fn survives_random_and_mutated_datagrams() {
    let mut rng = Rng(42);
    let mut s = Sim::new(12, Link::default());
    s.mtu = [700; 2];
    let mut valid = Vec::new();
    s.run(0.5, 0.016, |s| traffic(s, true));
    for w in &s.wires[0] {
        valid.push(w.2.clone());
    }
    let mut p = Peer::new(12);
    let mut c = Channel::new(12, false);
    for _ in 0..400 {
        p.queue_message();
        let s = p.ch.write(0.0, &[1; 2000], 16_000, &mut p.out, &mut p.lens);
        let mut at = 0;
        for &l in &p.lens[..s.datagrams as usize] {
            valid.push(p.out[at..at + l as usize].to_vec());
            at += l as usize;
        }
    }
    for round in 0..200_000u64 {
        let mut d = if rng.chance(0.2) || valid.is_empty() {
            let n = rng.below(64) as usize;
            let mut d = header(rng.below(8) as u32 + round as u32 / 10, 12, &[]);
            d.extend(rng.bytes(n));
            d
        } else {
            valid[rng.below(valid.len() as u64) as usize].clone()
        };
        for _ in 0..rng.below(4) {
            match rng.below(4) {
                0 if !d.is_empty() => {
                    let i = rng.below(d.len() as u64) as usize;
                    d[i] ^= 1 << rng.below(8);
                }
                1 => d.truncate(rng.below(d.len() as u64 + 1) as usize),
                2 => {
                    let n = rng.below(8) as usize;
                    d.extend(rng.bytes(n));
                }
                _ => {}
            }
        }
        let r = c.read(round as f64 * 0.001, &d);
        if r.status != RecvStatus::Drop {
            while c.take_message(&mut vec![0; NET_MAX_PAYLOAD]).is_some() {}
            while c.take_file().is_some() {}
        }
        if rng.chance(0.05) {
            c.write(round as f64 * 0.001, &[], 0, &mut p.out, &mut p.lens);
        }
        if rng.chance(0.001) {
            c.clear();
        }
        assert!(c.memory() <= 2 * (MESSAGE_CAP + FILE_CAP) + 2 * MAX_UNRELIABLE);
    }
}

#[test]
fn stateful_fuzz_two_channels() {
    for seed in 100..140u64 {
        let mut rng = Rng(seed);
        let link = Link {
            loss: rng.below(30) as f64 / 100.0,
            dup: rng.below(30) as f64 / 100.0,
            jitter: rng.below(100) as f64 / 1000.0,
            delay: rng.below(50) as f64 / 1000.0,
            ..Link::default()
        };
        let mut s = Sim::new(seed, link);
        for p in &mut s.peers {
            p.max_file = 5000;
            p.max_msg_bits = 20_000;
            p.gaps = true;
        }
        s.mtu = [MIN_MTU + rng.below(1000) as usize, MIN_MTU + rng.below(1000) as usize];
        let mut cleared = false;
        s.run(2.0, 0.005 + rng.below(30) as f64 / 1000.0, |s| {
            let big = s.rng.chance(0.5);
            let plan = traffic(s, big);
            let i = s.rng.below(2) as usize;
            match s.rng.below(200) {
                0 => {
                    s.peers[i].ch.clear();
                    cleared = true;
                }
                1 => s.peers[i].ch.set_background(s.rng.chance(0.5)),
                2 => s.peers[i].ch.set_reliable_budget(s.rng.below(5000) as usize),
                3 => s.mtu[i] = MIN_MTU + s.rng.below(1000) as usize,
                _ => {}
            }
            plan
        });
        s.links = [Link::default(); 2];
        s.run(20.0, 0.016, |_| [Some(0), Some(0)]);
        for i in 0..2 {
            assert!(!s.peers[i].ch.pending(), "seed {seed}");
            if !cleared {
                assert_eq!(s.peers[1 - i].expect, s.peers[i].queued, "seed {seed}");
            }
        }
    }
}

#[test]
fn file_cap_bounds_incoming_records() {
    let mut a = Channel::new(1, false);
    let mut b = Channel::new(1, false);
    b.set_file_cap(0);
    a.set_reliable_budget(NET_MAX_PAYLOAD);
    a.set_mtu(MAX_MTU);
    assert!(a.queue_file(1, b"ok.dat", 0, &[1; 100]));
    assert!(a.queue_file(2, b"big.dat", 0, &vec![1; NET_MAX_PAYLOAD + 300]));
    let mut out = vec![0; a.write_capacity()];
    let mut lens = [0; 255];
    for t in 0..64 {
        let s = a.write(f64::from(t), &[], 0, &mut out, &mut lens);
        let mut at = 0;
        for &len in &lens[..s.datagrams as usize] {
            b.read(f64::from(t), &out[at..at + len as usize]);
            at += len as usize;
        }
        let s = b.write(f64::from(t), &[], 0, &mut out, &mut lens);
        a.read(f64::from(t), &out[..s.bytes as usize]);
    }
    assert!(b.take_file().is_some_and(|f| f.id == 1));
    assert!(b.overflowed(), "a record over the cap breaks the channel");
}

#[test]
fn unreliable_capacity_always_fits() {
    for mtu in [MIN_MTU, 600, 1200] {
        let mut a = Channel::new(1, false);
        a.set_mtu(mtu);
        a.set_reliable_budget(NET_MAX_PAYLOAD);
        assert!(a.queue_message(&vec![7; 70_000], 70_000 * 8));
        let n = a.unreliable_capacity();
        let mut out = vec![0; a.write_capacity()];
        let s = a.write(0.0, &vec![1; n], (n * 8) as u32, &mut out, &mut [0; 255]);
        assert!(s.seq != 0 && s.unreliable, "mtu {mtu}: {n} bytes");
    }
}
