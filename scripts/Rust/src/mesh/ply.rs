//! PLY, ASCII and binary little-endian.

use super::text::Tokens;
use super::Mesh;

#[derive(Copy, Clone)]
enum Type {
    I8,
    U8,
    I16,
    U16,
    I32,
    U32,
    F32,
    F64,
}

impl Type {
    fn parse(name: &str) -> Option<Type> {
        Some(match name {
            "char" | "int8" => Type::I8,
            "uchar" | "uint8" => Type::U8,
            "short" | "int16" => Type::I16,
            "ushort" | "uint16" => Type::U16,
            "int" | "int32" => Type::I32,
            "uint" | "uint32" => Type::U32,
            "float" | "float32" => Type::F32,
            "double" | "float64" => Type::F64,
            _ => return None,
        })
    }
}

/// What a scalar property of a vertex means to us.
#[derive(Copy, Clone)]
enum Role {
    Position(usize),
    Normal(usize),
    Uv(usize),
    Other,
}

struct Property {
    count_type: Option<Type>, // set for lists
    kind: Type,
    role: Role,
    is_indices: bool,
}

struct Element {
    name: String,
    count: usize,
    properties: Vec<Property>,
}

/// Value source: text tokens or binary bytes.
enum Source<'a> {
    Text(Tokens<'a>),
    Binary(&'a [u8]),
}

impl Source<'_> {
    fn next(&mut self, kind: Type) -> Option<f64> {
        let bytes = match self {
            Source::Text(tokens) => return tokens.number(),
            Source::Binary(bytes) => bytes,
        };
        macro_rules! read {
            ($t:ty) => {{
                let (head, rest) = bytes.split_first_chunk()?;
                *bytes = rest;
                <$t>::from_le_bytes(*head) as f64
            }};
        }
        Some(match kind {
            Type::I8 => read!(i8),
            Type::U8 => read!(u8),
            Type::I16 => read!(i16),
            Type::U16 => read!(u16),
            Type::I32 => read!(i32),
            Type::U32 => read!(u32),
            Type::F32 => read!(f32),
            Type::F64 => read!(f64),
        })
    }
}

fn role(name: &str) -> Role {
    match name {
        "x" => Role::Position(0),
        "y" => Role::Position(1),
        "z" => Role::Position(2),
        "nx" => Role::Normal(0),
        "ny" => Role::Normal(1),
        "nz" => Role::Normal(2),
        "u" | "s" | "texture_u" => Role::Uv(0),
        "v" | "t" | "texture_v" => Role::Uv(1),
        _ => Role::Other,
    }
}

fn parse_header(header: &str, path: &str) -> Result<(String, Vec<Element>), String> {
    let mut format = String::new();
    let mut elements: Vec<Element> = Vec::new();
    for line in header.lines() {
        let mut words = line.split_ascii_whitespace();
        match words.next() {
            Some("format") => format = words.next().unwrap_or_default().to_string(),
            Some("element") => elements.push(Element {
                name: words.next().unwrap_or_default().to_string(),
                count: words.next().and_then(|n| n.parse().ok()).unwrap_or(0),
                properties: Vec::new(),
            }),
            Some("property") => {
                let Some(element) = elements.last_mut() else { continue };
                let first = words.next().unwrap_or_default();
                let list = first == "list";
                let count_type = if list { words.next().and_then(Type::parse) } else { None };
                let kind = if list { words.next().and_then(Type::parse) } else { Type::parse(first) };
                let name = words.next().unwrap_or_default();
                let (Some(kind), true) = (kind, !list || count_type.is_some()) else {
                    return Err(format!("Unsupported PLY property type in {path}"));
                };
                element.properties.push(Property {
                    count_type,
                    kind,
                    role: role(name),
                    is_indices: name == "vertex_indices" || name == "vertex_index",
                });
            }
            _ => {}
        }
    }
    Ok((format, elements))
}

pub fn parse(data: &[u8], path: &str) -> Result<Mesh, String> {
    let marker = b"end_header";
    let end = data
        .windows(marker.len())
        .position(|w| w == marker)
        .ok_or_else(|| format!("PLY header missing end_header: {path}"))?;
    let body_start = data[end..]
        .iter()
        .position(|&c| c == b'\n')
        .map(|i| end + i + 1)
        .ok_or_else(|| format!("PLY header is incomplete: {path}"))?;

    let (format, elements) = parse_header(&String::from_utf8_lossy(&data[..end]), path)?;
    let body = &data[body_start..];
    let mut source = match format.as_str() {
        "ascii" => Source::Text(Tokens::new(body)),
        "binary_little_endian" => Source::Binary(body),
        _ => return Err(format!("Unsupported PLY format '{format}' (only ascii and binary_little_endian)")),
    };

    let early = || format!("PLY data ends early: {path}");
    let mut mesh = Mesh::default();
    let mut face: Vec<u32> = Vec::new();
    for element in &elements {
        let is_vertex = element.name == "vertex";
        let is_face = element.name == "face";
        if element.properties.is_empty() {
            continue; // no data per row: a huge count would only spin
        }
        for _ in 0..element.count {
            let (mut position, mut normal, mut uv) = ([0.0f32; 3], [0.0f32; 3], [0.0f32; 2]);
            let (mut has_normal, mut has_uv) = (false, false);
            for property in &element.properties {
                if let Some(count_type) = property.count_type {
                    let count = source.next(count_type).ok_or_else(early)?;
                    if !(0.0..=1e6).contains(&count) {
                        return Err(format!("PLY list length is not valid: {path}"));
                    }
                    face.clear();
                    for _ in 0..count as usize {
                        let index = source.next(property.kind).ok_or_else(early)?;
                        // A negative index must stay invalid, not turn into vertex 0.
                        face.push(if index < 0.0 { u32::MAX } else { index as u32 });
                    }
                    if is_face && property.is_indices {
                        for k in 1..face.len().saturating_sub(1) {
                            mesh.indices.extend([face[0], face[k], face[k + 1]]);
                        }
                    }
                    continue;
                }
                let value = source.next(property.kind).ok_or_else(early)? as f32;
                if is_vertex {
                    match property.role {
                        Role::Position(i) => position[i] = value,
                        Role::Normal(i) => {
                            normal[i] = value;
                            has_normal = true;
                        }
                        Role::Uv(i) => {
                            uv[i] = value;
                            has_uv = true;
                        }
                        Role::Other => {}
                    }
                }
            }
            if is_vertex {
                if has_uv {
                    uv[1] = 1.0 - uv[1]; // PLY has v = 0 at the bottom, like OBJ
                }
                mesh.push_vertex(position, normal, uv);
                mesh.has_normals |= has_normal;
                mesh.has_uvs |= has_uv;
            }
        }
    }
    if mesh.indices.is_empty() || mesh.indices.len() % 3 != 0 {
        return Err(format!("PLY contains no faces: {path}"));
    }
    Ok(mesh)
}
