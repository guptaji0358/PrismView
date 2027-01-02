use super::{obj, ply, stl, Mesh};

#[test]
fn obj_negative_indices_and_fan() {
    let mesh = obj::parse(b"v 0 0 0\r\nv 1 0 0\r\nv 1 1 0\r\nv 0 1 0\r\nf -4 -3 -2 -1\r\n", "a").unwrap();
    assert_eq!(mesh.indices, [0, 1, 2, 0, 2, 3]);
    assert!(!mesh.has_normals && !mesh.has_uvs);
}

#[test]
fn obj_rejects_index_not_read_yet() {
    let error = obj::parse(b"v 0 0 0\nv 1 0 0\nf 1 2 3\nv 0 1 0\n", "a").unwrap_err();
    assert_eq!(error, "OBJ face index out of range: 3");
}

/// Several megabytes, so that the file is split between threads.
#[test]
fn obj_large_file_keeps_order_across_chunks() {
    let mut text = String::new();
    for i in 0..120_000 {
        text += &format!("v {i} 0 0\nv {i} 1 0\nv {i} 0 1\nvt 0 0.25\nf -3/-1 -2/-1 -1/{}\n", i + 1);
    }
    let mesh: Mesh = obj::parse(text.as_bytes(), "a").unwrap();
    assert_eq!(mesh.positions.len(), 360_000);
    assert_eq!(mesh.indices.len(), 360_000);
    assert!(mesh.indices.iter().enumerate().all(|(i, &v)| v as usize == i));
    assert_eq!(mesh.positions[359_997], [119_999.0, 0.0, 0.0]);
    assert_eq!(mesh.uvs[0], [0.0, 0.75]);
}

#[test]
fn stl_ascii_either_case() {
    let mesh = stl::parse(b"SOLID t\nFACET NORMAL 0 0 1\nVERTEX 0 0 0\nVERTEX 1 0 0\nVERTEX 0 1 0\n", "a").unwrap();
    assert_eq!(mesh.indices.len(), 3);
    assert!(mesh.has_normals);
}

#[test]
fn ply_binary_short_data_is_an_error() {
    let file = b"ply\nformat binary_little_endian 1.0\nelement vertex 2\nproperty float x\nend_header\n\0\0\0\0";
    assert_eq!(ply::parse(file, "a").unwrap_err(), "PLY data ends early: a");
}
