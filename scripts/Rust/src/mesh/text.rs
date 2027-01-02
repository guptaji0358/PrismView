//! Byte-level token helpers. Numbers that do not parse read as "no value",
//! the way a C++ stream extraction fails.

pub struct Tokens<'a> {
    data: &'a [u8],
    pos: usize,
}

impl<'a> Tokens<'a> {
    pub fn new(data: &'a [u8]) -> Self {
        Tokens { data, pos: 0 }
    }

    pub fn number<T: std::str::FromStr>(&mut self) -> Option<T> {
        std::str::from_utf8(self.next()?).ok()?.parse().ok()
    }

    /// Reads N numbers. Stops at the first bad one and leaves the rest at zero.
    pub fn floats<const N: usize>(&mut self) -> ([f32; N], bool) {
        let mut out = [0.0; N];
        for slot in &mut out {
            match self.number() {
                Some(v) => *slot = v,
                None => return (out, false),
            }
        }
        (out, true)
    }
}

impl<'a> Iterator for Tokens<'a> {
    type Item = &'a [u8];

    #[inline]
    fn next(&mut self) -> Option<&'a [u8]> {
        let data = self.data;
        let mut i = self.pos;
        while i < data.len() && data[i].is_ascii_whitespace() {
            i += 1;
        }
        let start = i;
        while i < data.len() && !data[i].is_ascii_whitespace() {
            i += 1;
        }
        self.pos = i;
        (i > start).then(|| &data[start..i])
    }
}

/// Leading integer of a field, like C `atoi`: 0 when there is none.
#[inline]
pub fn leading_int(field: &[u8]) -> i64 {
    let (sign, digits) = match field.first() {
        Some(b'-') => (-1, &field[1..]),
        Some(b'+') => (1, &field[1..]),
        _ => (1, field),
    };
    let mut value: i64 = 0;
    for &c in digits {
        if !c.is_ascii_digit() {
            break;
        }
        value = (value * 10 + i64::from(c - b'0')).min(i64::from(i32::MAX));
    }
    sign * value
}
