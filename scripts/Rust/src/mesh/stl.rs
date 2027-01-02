//! STL, binary and ASCII. Every triangle gets its own three vertices.

use super::text::Tokens;
use super::Mesh;

const HEADER: usize = 84; // 80 bytes of text, then the triangle count
const RECORD: usize = 50; // normal, three corners, attribute count

fn vec3(bytes: &[u8]) -> [f32; 3] {
    std::array::from_fn(|i| f32::from_le_bytes([bytes[4 * i], bytes[4 * i + 1], bytes[4 * i + 2], bytes[4 * i + 3]]))
}

pub fn parse(data: &[u8], path: &str) -> Result<Mesh, String> {
    if data.len() >= HEADER {
        let count = u64::from(u32::from_le_bytes([data[80], data[81], data[82], data[83]]));
        // Some exporters append bytes after the last triangle. A text file starts with "solid".
        let is_text = data[..5].eq_ignore_ascii_case(b"solid");
        let expected = HEADER as u64 + RECORD as u64 * count;
        let size = data.len() as u64;
        if expected == size || (!is_text && count > 0 && expected < size) {
            return Ok(binary(&data[HEADER..], count as usize));
        }
    }
    ascii(data, path)
}

fn binary(records: &[u8], count: usize) -> Mesh {
    let mut mesh = Mesh {
        positions: Vec::with_capacity(count * 3),
        normals: Vec::with_capacity(count * 3),
        uvs: vec![[0.0; 2]; count * 3],
        indices: (0..count as u32 * 3).collect(),
        has_normals: true,
        has_uvs: false,
    };
    for record in records.chunks_exact(RECORD).take(count) {
        let normal = vec3(record);
        for corner in 0..3 {
            mesh.positions.push(vec3(&record[12 + 12 * corner..]));
            mesh.normals.push(normal);
        }
    }
    mesh
}

/// Reads "facet normal nx ny nz" and "vertex x y z"; keywords in either case.
fn ascii(data: &[u8], path: &str) -> Result<Mesh, String> {
    let mut mesh = Mesh::default();
    let mut tokens = Tokens::new(data);
    let mut normal = [0.0; 3];
    while let Some(word) = tokens.next() {
        if word.eq_ignore_ascii_case(b"normal") {
            let (value, complete) = tokens.floats::<3>();
            normal = value;
            mesh.has_normals = true;
            if !complete {
                break;
            }
        } else if word.eq_ignore_ascii_case(b"vertex") {
            let (position, complete) = tokens.floats::<3>();
            mesh.indices.push(mesh.positions.len() as u32);
            mesh.push_vertex(position, normal, [0.0; 2]);
            if !complete {
                break;
            }
        }
    }
    if mesh.indices.is_empty() || mesh.indices.len() % 3 != 0 {
        return Err(format!("STL contains no complete triangles: {path}"));
    }
    Ok(mesh)
}
