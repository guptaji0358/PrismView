//! OBJ, STL and PLY readers for the converter and viewer, exposed over the C ABI.
//! UVs follow glTF (v = 0 at the top); the OBJ and PLY readers flip v.

mod obj;
mod ply;
mod stl;
mod text;

use std::ffi::{CStr, CString};
use std::fs;
use std::os::raw::{c_char, c_int};
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::ptr;

#[derive(Default, Debug)]
pub struct Mesh {
    pub positions: Vec<[f32; 3]>,
    pub normals: Vec<[f32; 3]>,
    pub uvs: Vec<[f32; 2]>,
    pub indices: Vec<u32>, // triangles, 3 per face
    pub has_normals: bool,
    pub has_uvs: bool,
}

impl Mesh {
    fn push_vertex(&mut self, p: [f32; 3], n: [f32; 3], uv: [f32; 2]) {
        self.positions.push(p);
        self.normals.push(n);
        self.uvs.push(uv);
    }
}

#[repr(C)]
#[derive(Copy, Clone)]
pub enum PvMeshFormat {
    Obj = 0,
    Stl = 1,
    Ply = 2,
}

/// Borrowed view of a parsed mesh. `owner` holds the memory until `pv_mesh_free`.
#[repr(C)]
pub struct PvMesh {
    pub positions: *const f32, // 3 per vertex
    pub normals: *const f32,   // 3 per vertex
    pub uvs: *const f32,       // 2 per vertex
    pub indices: *const u32,
    pub vertex_count: usize,
    pub index_count: usize,
    pub has_normals: u8,
    pub has_uvs: u8,
    pub error: *mut c_char, // null on success
    owner: *mut Mesh,
}

pub fn read_mesh(path: &str, format: PvMeshFormat) -> Result<Mesh, String> {
    let data = fs::read(path).map_err(|_| format!("Cannot open {path}"))?;
    match format {
        PvMeshFormat::Obj => obj::parse(&data, path),
        PvMeshFormat::Stl => stl::parse(&data, path),
        PvMeshFormat::Ply => ply::parse(&data, path),
    }
}

fn empty() -> PvMesh {
    PvMesh {
        positions: ptr::null(),
        normals: ptr::null(),
        uvs: ptr::null(),
        indices: ptr::null(),
        vertex_count: 0,
        index_count: 0,
        has_normals: 0,
        has_uvs: 0,
        error: ptr::null_mut(),
        owner: ptr::null_mut(),
    }
}

fn failed(message: &str) -> PvMesh {
    let clean = message.replace('\0', " ");
    PvMesh {
        error: CString::new(clean).map_or(ptr::null_mut(), CString::into_raw),
        ..empty()
    }
}

/// # Safety
/// `utf8_path` must be null or a NUL-terminated string. Free the result with `pv_mesh_free`.
#[no_mangle]
pub unsafe extern "C" fn pv_mesh_read(utf8_path: *const c_char, format: c_int) -> PvMesh {
    if utf8_path.is_null() {
        return failed("No input path");
    }
    let format = match format {
        0 => PvMeshFormat::Obj,
        1 => PvMeshFormat::Stl,
        2 => PvMeshFormat::Ply,
        _ => return failed("Unknown mesh format"),
    };
    let path = CStr::from_ptr(utf8_path).to_string_lossy().into_owned();
    // A panic must not cross into C++.
    match catch_unwind(AssertUnwindSafe(|| read_mesh(&path, format))) {
        Ok(Ok(mesh)) => {
            let owner = Box::new(mesh);
            let mut out = empty();
            out.positions = owner.positions.as_ptr().cast();
            out.normals = owner.normals.as_ptr().cast();
            out.uvs = owner.uvs.as_ptr().cast();
            out.indices = owner.indices.as_ptr();
            out.vertex_count = owner.positions.len();
            out.index_count = owner.indices.len();
            out.has_normals = owner.has_normals.into();
            out.has_uvs = owner.has_uvs.into();
            out.owner = Box::into_raw(owner);
            out
        }
        Ok(Err(message)) => failed(&message),
        Err(_) => failed(&format!("Could not read {path}")),
    }
}

/// # Safety
/// `mesh` must be null or a value returned by `pv_mesh_read`. Safe to call twice.
#[no_mangle]
pub unsafe extern "C" fn pv_mesh_free(mesh: *mut PvMesh) {
    let Some(mesh) = mesh.as_mut() else { return };
    if !mesh.error.is_null() {
        drop(CString::from_raw(mesh.error));
    }
    if !mesh.owner.is_null() {
        drop(Box::from_raw(mesh.owner));
    }
    *mesh = empty();
}

#[cfg(test)]
mod tests;
