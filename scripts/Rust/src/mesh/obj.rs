//! Wavefront OBJ. Lines are parsed on several threads; faces are then joined in file order,
//! because an index may be relative to the number of vertices read so far.

use super::text::{leading_int, Tokens};
use super::Mesh;

const MIN_CHUNK_BYTES: usize = 1 << 20;

struct Corner<'a> {
    token: &'a [u8],
    v: i64,
    vt: Option<i64>,
    vn: Option<i64>,
}

struct Face {
    corners: usize,
    // Values read in this chunk before the face.
    v: usize,
    vt: usize,
    vn: usize,
}

#[derive(Default)]
struct Chunk<'a> {
    v: Vec<[f32; 3]>,
    vt: Vec<[f32; 2]>,
    vn: Vec<[f32; 3]>,
    corners: Vec<Corner<'a>>,
    faces: Vec<Face>,
}

fn parse_corner(token: &[u8]) -> Corner<'_> {
    let mut fields = token.split(|&c| c == b'/');
    let v = leading_int(fields.next().unwrap_or_default());
    let mut optional = || fields.next().filter(|f| !f.is_empty()).map(leading_int);
    let vt = optional();
    let vn = optional();
    Corner { token, v, vt, vn }
}

fn parse_chunk(data: &[u8]) -> Chunk<'_> {
    let mut chunk = Chunk::default();
    for line in data.split(|&c| c == b'\n') {
        let mut tokens = Tokens::new(line);
        match tokens.next() {
            Some(b"v") => chunk.v.push(tokens.floats::<3>().0),
            Some(b"vn") => chunk.vn.push(tokens.floats::<3>().0),
            Some(b"vt") => {
                let [u, v] = tokens.floats::<2>().0;
                chunk.vt.push([u, 1.0 - v]); // OBJ has v = 0 at the bottom
            }
            Some(b"f") => {
                let before = chunk.corners.len();
                chunk.corners.extend(tokens.map(parse_corner));
                chunk.faces.push(Face {
                    corners: chunk.corners.len() - before,
                    v: chunk.v.len(),
                    vt: chunk.vt.len(),
                    vn: chunk.vn.len(),
                });
            }
            _ => {}
        }
    }
    chunk
}

/// Cuts the file into pieces that end on a line break.
fn split_lines(data: &[u8], pieces: usize) -> Vec<&[u8]> {
    let step = data.len() / pieces.max(1) + 1;
    let mut out = Vec::with_capacity(pieces);
    let mut rest = data;
    while rest.len() > step {
        let cut = rest[step..].iter().position(|&c| c == b'\n').map_or(rest.len(), |i| step + i + 1);
        let (head, tail) = rest.split_at(cut);
        out.push(head);
        rest = tail;
    }
    if !rest.is_empty() {
        out.push(rest);
    }
    out
}

/// OBJ indices count from 1; negative ones count back from the latest value.
fn resolve(raw: i64, count: usize) -> Option<usize> {
    let index = if raw > 0 { raw - 1 } else if raw < 0 { count as i64 + raw } else { return None };
    usize::try_from(index).ok().filter(|&i| i < count)
}

const NONE: u32 = u32::MAX;

/// One output vertex per distinct v/vt/vn, found through a chain per position.
struct Entry {
    vt: u32,
    vn: u32,
    next: u32,
}

pub fn parse(data: &[u8], path: &str) -> Result<Mesh, String> {
    let threads = std::thread::available_parallelism().map_or(1, |n| n.get());
    let pieces = split_lines(data, threads.min(data.len() / MIN_CHUNK_BYTES + 1));
    let chunks: Vec<Chunk> = std::thread::scope(|scope| {
        let workers: Vec<_> = pieces.iter().map(|&p| scope.spawn(move || parse_chunk(p))).collect();
        workers.into_iter().map(|w| w.join().expect("OBJ worker")).collect()
    });
    build(&chunks, path)
}

fn build(chunks: &[Chunk], path: &str) -> Result<Mesh, String> {
    let v: Vec<[f32; 3]> = chunks.iter().flat_map(|c| c.v.iter().copied()).collect();
    let vt: Vec<[f32; 2]> = chunks.iter().flat_map(|c| c.vt.iter().copied()).collect();
    let vn: Vec<[f32; 3]> = chunks.iter().flat_map(|c| c.vn.iter().copied()).collect();

    let mut mesh = Mesh::default();
    let mut head = vec![NONE; v.len()];
    let mut entries: Vec<Entry> = Vec::new();
    let mut face_indices = Vec::new();
    let (mut base_v, mut base_vt, mut base_vn) = (0, 0, 0);
    for chunk in chunks {
        let mut corners = chunk.corners.iter();
        for face in &chunk.faces {
            face_indices.clear();
            let (count_v, count_vt, count_vn) = (base_v + face.v, base_vt + face.vt, base_vn + face.vn);
            for corner in corners.by_ref().take(face.corners) {
                let bad = || format!("OBJ face index out of range: {}", String::from_utf8_lossy(corner.token));
                let vi = resolve(corner.v, count_v).ok_or_else(bad)?;
                let ti = match corner.vt {
                    Some(raw) => resolve(raw, count_vt).ok_or_else(bad)? as u32,
                    None => NONE,
                };
                let ni = match corner.vn {
                    Some(raw) => resolve(raw, count_vn).ok_or_else(bad)? as u32,
                    None => NONE,
                };
                let mut at = head[vi];
                while at != NONE && (entries[at as usize].vt != ti || entries[at as usize].vn != ni) {
                    at = entries[at as usize].next;
                }
                if at == NONE {
                    // Entry numbers and output vertex numbers are the same.
                    at = entries.len() as u32;
                    entries.push(Entry { vt: ti, vn: ni, next: head[vi] });
                    head[vi] = at;
                    let normal = vn.get(ni as usize).copied().unwrap_or_default();
                    let uv = vt.get(ti as usize).copied().unwrap_or_default();
                    mesh.push_vertex(v[vi], normal, uv);
                    mesh.has_normals |= ni != NONE;
                    mesh.has_uvs |= ti != NONE;
                }
                face_indices.push(at);
            }
            // Fan triangulation for polygons with more than three corners.
            for k in 1..face_indices.len().saturating_sub(1) {
                mesh.indices.extend([face_indices[0], face_indices[k], face_indices[k + 1]]);
            }
        }
        base_v += chunk.v.len();
        base_vt += chunk.vt.len();
        base_vn += chunk.vn.len();
    }
    if mesh.indices.is_empty() {
        return Err(format!("OBJ contains no faces: {path}"));
    }
    Ok(mesh)
}
