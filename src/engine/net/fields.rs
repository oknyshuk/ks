// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

//! Entity field lists: the changed prop indices of a delta, then each prop's encoded value, which is
//! only measured here (C++ decodes it later from the recorded offsets). Matches `CDeltaBitsReader`
//! and the `SkipProp` functions of `engine/dt_encode.cpp` bit for bit.

const COORD: u32 = 1 << 1;
const NOSCALE: u32 = 1 << 2;
const NORMAL: u32 = 1 << 5;
const COORD_MP: u32 = 1 << 12;
const COORD_MP_LOWPRECISION: u32 = 1 << 13;
const COORD_MP_INTEGRAL: u32 = 1 << 14;
const CELL_COORD: u32 = 1 << 15;
const CELL_COORD_LOWPRECISION: u32 = 1 << 16;
const VARINT: u32 = 1 << 19;
/// Float encodings whose size doesn't depend on the prop's bit count.
const FIXED_SIZE: u32 = COORD | COORD_MP | COORD_MP_LOWPRECISION | COORD_MP_INTEGRAL | NOSCALE | NORMAL;

const INT: u8 = 0;
const FLOAT: u8 = 1;
const VECTOR: u8 = 2;
const VECTOR_XY: u8 = 3;
const STRING: u8 = 4;
const ARRAY: u8 = 5;
const INT64: u8 = 7;

const END_MARKER: u32 = 0xfff;
const MAX_PROPS: usize = 4096;

#[derive(Clone, Copy)]
struct Prop {
    kind: u8,
    flags: u32,
    bits: u32,
    length_bits: u32,
    element: u32,
}

/// The flattened props of one receive table, then the element props of its arrays.
#[derive(Default)]
pub struct Schema {
    props: Vec<Prop>,
    fields: usize,
}

impl Schema {
    /// Appends a prop; `element` is the schema index of an array's element prop. Values come from the
    /// server and are rejected unless decodable.
    pub fn add_prop(&mut self, kind: u8, flags: u32, bits: u32, length_bits: u32, element: i32) -> bool {
        let ok = match kind {
            INT => flags & VARINT != 0 || bits <= 32,
            FLOAT | VECTOR | VECTOR_XY => flags & FIXED_SIZE != 0 || bits <= 32,
            INT64 => flags & VARINT != 0 || (33..=64).contains(&bits),
            STRING => true,
            ARRAY => (1..=32).contains(&length_bits) && element >= 0,
            _ => false,
        };
        if !ok || self.props.len() == MAX_PROPS {
            return false;
        }
        self.props.push(Prop { kind, flags, bits, length_bits, element: u32::try_from(element).unwrap_or(0) });
        true
    }

    /// Marks the first `fields` props as those a field path can name; checks array elements.
    pub fn seal(&mut self, fields: usize) -> bool {
        let n = self.props.len();
        let elements_ok = self.props.iter().all(|p| p.kind != ARRAY || self.props.get(p.element as usize).is_some_and(|e| e.kind != ARRAY));
        self.fields = fields.min(n);
        fields <= n && elements_ok
    }
}

struct Bits<'a> {
    data: &'a [u8],
    pos: usize,
    end: usize,
}

impl Bits<'_> {
    fn read(&mut self, n: u32) -> Option<u32> {
        if self.end - self.pos < n as usize {
            return None;
        }
        let mut v = 0u64;
        for i in 0..n as usize {
            let at = self.pos + i;
            v |= u64::from(self.data.get(at >> 3)? >> (at & 7) & 1) << i;
        }
        self.pos += n as usize;
        u32::try_from(v).ok()
    }

    fn skip(&mut self, n: usize) -> Option<()> {
        (self.end - self.pos >= n).then(|| self.pos += n)
    }

    fn varint(&mut self, max_bytes: u32) -> Option<()> {
        for _ in 0..max_bytes {
            if self.read(8)? & 0x80 == 0 {
                break;
            }
        }
        Some(())
    }

    fn prop_index(&mut self, new_scheme: bool) -> Option<u32> {
        if new_scheme && self.read(1)? == 1 {
            return self.read(3);
        }
        let ret = self.read(7)?;
        Some(match ret & 0x60 {
            0x20 => ret & !0x60 | self.read(2)? << 5,
            0x40 => ret & !0x60 | self.read(4)? << 5,
            0x60 => ret & !0x60 | self.read(7)? << 5,
            _ => ret,
        })
    }

    fn coord_mp(&mut self, integral: bool, low_precision: bool) -> Option<()> {
        let in_bounds = self.read(1)? == 1;
        let integer = if in_bounds { 11 } else { 14 };
        if integral {
            if self.read(1)? == 1 {
                self.skip(1 + integer)?;
            }
        } else {
            let has_int = self.read(1)? == 1;
            self.skip(1 + if has_int { integer } else { 0 } + if low_precision { 3 } else { 5 })?;
        }
        Some(())
    }

    fn float(&mut self, p: &Prop) -> Option<()> {
        let f = p.flags;
        let bits = p.bits as usize;
        if f & COORD != 0 {
            let v = self.read(2)?;
            if v != 0 {
                self.skip(1 + if v & 1 != 0 { 14 } else { 0 } + if v & 2 != 0 { 5 } else { 0 })?;
            }
            Some(())
        } else if f & COORD_MP != 0 {
            self.coord_mp(false, false)
        } else if f & COORD_MP_LOWPRECISION != 0 {
            self.coord_mp(false, true)
        } else if f & COORD_MP_INTEGRAL != 0 {
            self.coord_mp(true, false)
        } else if f & NOSCALE != 0 {
            self.skip(32)
        } else if f & NORMAL != 0 {
            self.skip(12)
        } else if f & CELL_COORD != 0 {
            self.skip(bits + 5)
        } else if f & CELL_COORD_LOWPRECISION != 0 {
            self.skip(bits + 3)
        } else {
            // CELL_COORD_INTEGRAL and plain floats both take `bits`.
            self.skip(bits)
        }
    }

    fn prop(&mut self, schema: &Schema, p: &Prop) -> Option<()> {
        match p.kind {
            INT | INT64 if p.flags & VARINT != 0 => self.varint(if p.kind == INT { 5 } else { 10 }),
            INT | INT64 => self.skip(p.bits as usize),
            FLOAT => self.float(p),
            VECTOR => {
                self.float(p)?;
                self.float(p)?;
                if p.flags & NORMAL != 0 { self.skip(1) } else { self.float(p) }
            }
            VECTOR_XY => {
                self.float(p)?;
                self.float(p)
            }
            STRING => {
                let len = self.read(9)? as usize;
                self.skip(len * 8)
            }
            ARRAY => {
                let element = schema.props.get(p.element as usize)?;
                for _ in 0..self.read(p.length_bits)? {
                    self.prop(schema, element)?;
                }
                Some(())
            }
            _ => None,
        }
    }
}

/// Reads a field list from bits `[start, end)` of `data`, None if malformed.
///
/// The changed props' indices go into `paths` and their value offsets, relative to the end of the
/// index list, into `offsets`. Returns the field count and narrows `[start, end)` to the values.
pub fn read_fields(schema: &Schema, data: &[u8], start: &mut usize, end: &mut usize, paths: &mut [u16], offsets: &mut [u32]) -> Option<usize> {
    let mut bits = Bits { data, pos: *start, end: (*end).min(data.len() * 8) };
    let (values, n) = read(schema, &mut bits, paths, offsets)?;
    (*start, *end) = (values, bits.pos);
    Some(n)
}

fn read(schema: &Schema, bits: &mut Bits<'_>, paths: &mut [u16], offsets: &mut [u32]) -> Option<(usize, usize)> {
    if bits.pos > bits.end {
        return None;
    }
    let new_scheme = bits.read(1)? == 1;
    let (mut next, mut n) = (0, 0);
    loop {
        let index = if new_scheme && bits.read(1)? == 1 {
            next
        } else {
            match bits.prop_index(new_scheme)? {
                END_MARKER => break,
                diff => next + diff as usize,
            }
        };
        if index >= schema.fields {
            return None;
        }
        *paths.get_mut(n)? = u16::try_from(index).ok()?;
        next = index + 1;
        n += 1;
    }
    let data_start = bits.pos;
    for (i, &path) in paths.iter().take(n).enumerate() {
        *offsets.get_mut(i)? = u32::try_from(bits.pos - data_start).ok()?;
        bits.prop(schema, schema.props.get(usize::from(path))?)?;
    }
    Some((data_start, n))
}
