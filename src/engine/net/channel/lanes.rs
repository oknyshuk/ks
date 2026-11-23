// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

//! Reliable lanes: byte streams of records (`nbits varint, ceil(nbits / 8) bytes`), go-back-N.
//! The receiver takes a chunk only if it starts at or before its contiguous end, so the sender can
//! replay the receiver's state exactly from the acked packets, in seq order.

use std::collections::VecDeque;

const MAX_RECORDS: usize = 1 << 16;
const BODY_RESERVE: usize = 1 << 16;

fn wide(n: usize) -> u64 {
    u64::try_from(n).unwrap_or(u64::MAX)
}

fn narrow(n: u64) -> usize {
    usize::try_from(n).unwrap_or(usize::MAX)
}

pub(crate) struct SendLane {
    cap: usize,
    /// The stream from `base`, the first byte the receiver isn't known to have.
    buf: VecDeque<u8>,
    starts: VecDeque<u64>,
    pub(crate) base: u64,
    pub(crate) cursor: u64,
    high: u64,
    #[cfg(test)]
    pub(crate) resent: u64,
}

impl SendLane {
    pub(crate) const fn new(cap: usize) -> Self {
        Self {
            cap,
            buf: VecDeque::new(),
            starts: VecDeque::new(),
            base: 0,
            cursor: 0,
            high: 0,
            #[cfg(test)]
            resent: 0,
        }
    }

    pub(crate) fn end(&self) -> u64 {
        self.base + wide(self.buf.len())
    }

    pub(crate) fn unsent(&self) -> usize {
        narrow(self.end() - self.cursor)
    }

    pub(crate) const fn pending(&self) -> bool {
        !self.buf.is_empty()
    }

    #[cfg(test)]
    pub(crate) const fn memory(&self) -> usize {
        self.buf.len() + self.starts.len() * 8
    }

    /// Appends a record; the last byte is masked by `mask`. False if it exceeds the caps.
    pub(crate) fn push(&mut self, pieces: &[&[u8]], mask: u8) -> bool {
        let len = pieces.iter().map(|p| p.len()).fold(0, usize::saturating_add);
        if self.buf.len().saturating_add(len) > self.cap || self.starts.len() >= MAX_RECORDS {
            return false;
        }
        self.starts.push_back(self.end());
        for piece in pieces {
            self.buf.extend(*piece);
        }
        if let Some(last) = self.buf.back_mut() {
            *last &= mask;
        }
        true
    }

    /// Copies `len` bytes from the cursor.
    pub(crate) fn copy(&self, len: usize, out: &mut Vec<u8>) {
        let from = narrow(self.cursor - self.base);
        let to = from.saturating_add(len).min(self.buf.len());
        let (a, b) = self.buf.as_slices();
        out.extend_from_slice(a.get(from.min(a.len())..to.min(a.len())).unwrap_or_default());
        out.extend_from_slice(b.get(from.saturating_sub(a.len())..to.saturating_sub(a.len())).unwrap_or_default());
    }

    pub(crate) fn sent(&mut self, len: usize) {
        let len = wide(len);
        #[cfg(test)]
        {
            self.resent += len.min(self.high.saturating_sub(self.cursor));
        }
        self.cursor += len;
        self.high = self.high.max(self.cursor);
    }

    /// The receiver took `[offset, offset + len)`. True if that moved `base`.
    pub(crate) fn acked(&mut self, offset: u64, len: u64) -> bool {
        let end = offset.saturating_add(len);
        if offset > self.base || end <= self.base {
            return false;
        }
        let n = narrow(end - self.base).min(self.buf.len());
        self.buf.drain(..n);
        self.base += wide(n);
        while self.starts.get(1).is_some_and(|&s| s <= self.base) {
            self.starts.pop_front();
        }
        if self.buf.is_empty() {
            self.starts.clear();
        }
        self.cursor = self.cursor.max(self.base);
        self.high = self.high.max(self.base);
        true
    }

    pub(crate) const fn rewind(&mut self) {
        self.cursor = self.base;
    }

    /// Drops the records of which no byte was ever sent.
    pub(crate) fn clear(&mut self) {
        while let Some(&start) = self.starts.back()
            && start >= self.high
        {
            self.buf.truncate(narrow(start - self.base));
            self.starts.pop_back();
        }
    }
}

pub(crate) struct RecvLane {
    max_bits: u64,
    whole_bytes: bool,
    ready_cap: usize,
    pub(crate) contig: u64,
    header: u64,
    shift: u32,
    record: Option<(u32, usize)>,
    body: Vec<u8>,
    ready: VecDeque<(u32, Vec<u8>)>,
    ready_bytes: usize,
    pub(crate) broken: bool,
}

impl RecvLane {
    pub(crate) const fn new(max_bits: u64, whole_bytes: bool, ready_cap: usize) -> Self {
        Self {
            max_bits,
            whole_bytes,
            ready_cap,
            contig: 0,
            header: 0,
            shift: 0,
            record: None,
            body: Vec::new(),
            ready: VecDeque::new(),
            ready_bytes: 0,
            broken: false,
        }
    }

    #[cfg(test)]
    pub(crate) const fn memory(&self) -> usize {
        self.body.capacity() + self.ready_bytes
    }

    pub(crate) fn accept(&mut self, offset: u64, data: &[u8]) {
        if self.broken || offset > self.contig {
            return;
        }
        if let Some(fresh) = data.get(narrow(self.contig - offset)..)
            && !fresh.is_empty()
        {
            self.contig += wide(fresh.len());
            self.feed(fresh);
        }
    }

    fn feed(&mut self, mut data: &[u8]) {
        while !data.is_empty() && !self.broken {
            if let Some((nbits, bytes)) = self.record {
                let n = (bytes - self.body.len()).min(data.len());
                let Some((head, rest)) = data.split_at_checked(n) else { break };
                self.body.extend_from_slice(head);
                data = rest;
                if self.body.len() == bytes {
                    self.complete(nbits, bytes);
                }
            } else if let Some((&b, rest)) = data.split_first() {
                data = rest;
                self.header |= u64::from(b & 0x7f) << self.shift;
                self.shift += 7;
                if b & 0x80 != 0 {
                    self.broken = self.shift >= 35;
                    continue;
                }
                let nbits = std::mem::take(&mut self.header);
                self.shift = 0;
                if nbits == 0 || nbits > self.max_bits || (self.whole_bytes && !nbits.is_multiple_of(8)) {
                    self.broken = true;
                    break;
                }
                let bytes = narrow(nbits.div_ceil(8));
                self.record = u32::try_from(nbits).ok().map(|nbits| (nbits, bytes));
                self.broken = self.record.is_none();
                self.body = Vec::with_capacity(bytes.min(BODY_RESERVE));
            }
        }
    }

    fn complete(&mut self, nbits: u32, bytes: usize) {
        self.record = None;
        self.ready_bytes += bytes;
        if self.ready_bytes > self.ready_cap {
            self.broken = true;
            return;
        }
        self.ready.push_back((nbits, std::mem::take(&mut self.body)));
    }

    /// Records larger than `max_bits` break the lane; ready records are bounded by twice that.
    pub(crate) fn set_cap(&mut self, max_bits: u64) {
        self.max_bits = max_bits;
        self.ready_cap = usize::try_from(max_bits / 4).unwrap_or(usize::MAX);
    }

    pub(crate) fn next_bits(&self) -> Option<u32> {
        self.ready.front().map(|r| r.0)
    }

    pub(crate) fn pop(&mut self) -> Option<(u32, Vec<u8>)> {
        let record = self.ready.pop_front()?;
        self.ready_bytes -= record.1.len();
        Some(record)
    }

    /// Bytes received and total of the record in progress.
    pub(crate) fn progress(&self) -> Option<(usize, usize)> {
        self.record.map(|(_, bytes)| (self.body.len(), bytes))
    }

    pub(crate) fn clear(&mut self) {
        self.ready.clear();
        self.ready_bytes = 0;
    }
}
