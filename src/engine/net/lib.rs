// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

//! Channel: the packet layer (sequencing, acks, reliable lanes, fragmentation).
//! Fields: `SendTable` field-list parsing.

pub mod channel;
mod fields;

pub use channel::{Channel, Discard, FileRecord, Lane, Recv, RecvStatus, Sent};
pub use fields::{Schema, read_fields};

pub(crate) const NET_MAX_PAYLOAD: usize = 262_144 - 4;

#[cfg(test)]
mod tests;
