pub mod mesh;

use std::ffi::{CStr, CString};
use std::fs::{self, File};
use std::io::Read;
use std::os::raw::c_char;
use std::path::{Path, PathBuf};
use std::ptr;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Mutex, OnceLock};

const MAX_SUPPORTED_FILE_BYTES: u64 = 2 * 1024 * 1024 * 1024; // 2 GiB safety limit
const MAX_RECENT_FILES: usize = 10;
const GLB_MAGIC: u32 = 0x4654_6C67; // "glTF" little-endian
const STL_MAX_REASONABLE_TRIS: u32 = 100_000_000;

// Same lists as scripts/Cpp/include/ModelFormats.h.
const ASSIMP_EXTENSIONS: &[&str] = &[
    "3ds", "3mf", "ac", "amf", "ase", "b3d", "cob", "dae", "dxf", "hmp", "ifc", "iqm", "irr", "irrmesh",
    "lwo", "lws", "md2", "md3", "md5mesh", "mdc", "mdl", "ms3d", "ndo", "nff", "off", "pmx", "q3o", "q3s",
    "sib", "smd", "ter", "x", "x3d", "xgl", "zgl",
];
const BLENDER_EXTENSIONS: &[&str] = &["blend", "usd", "usda", "usdc", "usdz", "abc"];

static GENERATION_COUNTER: AtomicU64 = AtomicU64::new(0);
static RECENT_FILES: OnceLock<Mutex<Vec<String>>> = OnceLock::new();

fn recent_store() -> &'static Mutex<Vec<String>> {
    RECENT_FILES.get_or_init(|| Mutex::new(Vec::new()))
}

#[repr(C)]
#[derive(Debug, Copy, Clone, PartialEq, Eq)]
pub enum PvStatus {
    Ok = 0,
    InvalidArgument = 1,
    FileNotFound = 2,
    IoError = 3,
    UnsupportedFormat = 4,
    CorruptFile = 5,
    FileTooLarge = 6,
    PlannedFormat = 7,
}

#[repr(C)]
#[derive(Debug, Copy, Clone, PartialEq, Eq)]
pub enum PvModelFormat {
    Unknown = 0,
    Glb = 1,
    Gltf = 2,
    Obj = 3,
    StlBinary = 4,
    StlAscii = 5,
    Fbx = 6,
    Ply = 7,
    Assimp = 8,
    Blender = 9,
}

#[repr(C)]
pub struct PvFileProbe {
    pub status: PvStatus,
    pub format: PvModelFormat,
    pub file_size_bytes: u64,
    pub expected_triangles_hint: u32,
    pub is_supported: u8,
    pub canonical_path: *mut c_char,
    pub format_label: *mut c_char,
    pub message: *mut c_char,
}

fn to_c_string(s: &str) -> *mut c_char {
    // Replace interior NULs safely so CString never panics.
    let sanitized = s.replace('\0', "");
    CString::new(sanitized).map(|c| c.into_raw()).unwrap_or(ptr::null_mut())
}

fn set_c_string(slot: &mut *mut c_char, s: &str) {
    unsafe { pv_string_free(*slot) };
    *slot = to_c_string(s);
}

fn format_label(fmt: PvModelFormat) -> &'static str {
    match fmt {
        PvModelFormat::Unknown => "Unknown",
        PvModelFormat::Glb => "glTF Binary (.glb)",
        PvModelFormat::Gltf => "glTF 2.0 (.gltf)",
        PvModelFormat::Obj => "Wavefront OBJ (.obj)",
        PvModelFormat::StlBinary => "STL Binary (.stl)",
        PvModelFormat::StlAscii => "STL ASCII (.stl)",
        PvModelFormat::Fbx => "Autodesk FBX (.fbx)",
        PvModelFormat::Ply => "Stanford PLY (.ply)",
        // The probe replaces these two with the file's own extension.
        PvModelFormat::Assimp => "3D model",
        PvModelFormat::Blender => "Blender import",
    }
}

fn probe_path_internal(path_str: &str) -> PvFileProbe {
    let mut probe = PvFileProbe {
        status: PvStatus::Ok,
        format: PvModelFormat::Unknown,
        file_size_bytes: 0,
        expected_triangles_hint: 0,
        is_supported: 0,
        canonical_path: ptr::null_mut(),
        format_label: to_c_string("Unknown"),
        message: to_c_string(""),
    };

    let trimmed = path_str.trim();
    if trimmed.is_empty() {
        probe.status = PvStatus::InvalidArgument;
        set_c_string(&mut probe.message, "File path is empty.");
        return probe;
    }

    let path = Path::new(trimmed);
    if !path.exists() {
        probe.status = PvStatus::FileNotFound;
        set_c_string(&mut probe.message, "File does not exist.");
        return probe;
    }
    if !path.is_file() {
        probe.status = PvStatus::InvalidArgument;
        set_c_string(&mut probe.message, "Path is not a regular file.");
        return probe;
    }

    let meta = match fs::metadata(path) {
        Ok(m) => m,
        Err(e) => {
            probe.status = PvStatus::IoError;
            set_c_string(&mut probe.message, &format!("Unable to read file metadata: {e}"));
            return probe;
        }
    };

    let file_size = meta.len();
    probe.file_size_bytes = file_size;

    let canonical = fs::canonicalize(path)
        .map(|p| {
            let s = p.to_string_lossy().to_string();
            // Strip Windows verbatim prefix \\?\ for clean UI display and C++ path APIs.
            // A network path comes back as \\?\UNC\server\share and must keep its two backslashes.
            if let Some(share) = s.strip_prefix(r"\\?\UNC\") {
                format!(r"\\{share}")
            } else if let Some(stripped) = s.strip_prefix(r"\\?\") {
                stripped.to_string()
            } else {
                s
            }
        })
        .unwrap_or_else(|_| trimmed.to_string());
    probe.canonical_path = to_c_string(&canonical);

    if file_size == 0 {
        probe.status = PvStatus::CorruptFile;
        set_c_string(&mut probe.message, "File is empty (0 bytes).");
        return probe;
    }

    if file_size > MAX_SUPPORTED_FILE_BYTES {
        probe.status = PvStatus::FileTooLarge;
        set_c_string(&mut probe.message, "File exceeds the 2 GiB safety limit.");
        return probe;
    }

    let mut header = [0u8; 256];
    let bytes_read = match File::open(path).and_then(|mut f| f.read(&mut header)) {
        Ok(n) => n,
        Err(e) => {
            probe.status = PvStatus::IoError;
            set_c_string(&mut probe.message, &format!("Unable to open file for reading: {e}"));
            return probe;
        }
    };
    let head = &header[..bytes_read];

    let ext = path
        .extension()
        .and_then(|e| e.to_str())
        .map(|s| s.to_ascii_lowercase())
        .unwrap_or_default();

    // Detect format using magic bytes first, then extension.
    let fmt = if head.len() >= 4 && u32::from_le_bytes([head[0], head[1], head[2], head[3]]) == GLB_MAGIC {
        PvModelFormat::Glb
    } else if ext == "glb" {
        PvModelFormat::Glb
    } else if ext == "gltf" {
        PvModelFormat::Gltf
    } else if ext == "obj" {
        PvModelFormat::Obj
    } else if ext == "stl" {
        if is_ascii_stl(head, file_size) {
            PvModelFormat::StlAscii
        } else {
            PvModelFormat::StlBinary
        }
    } else if ext == "fbx" || head.starts_with(b"Kaydara FBX Binary") {
        PvModelFormat::Fbx
    } else if ext == "ply" {
        PvModelFormat::Ply
    } else if ASSIMP_EXTENSIONS.contains(&ext.as_str()) {
        PvModelFormat::Assimp
    } else if BLENDER_EXTENSIONS.contains(&ext.as_str()) {
        PvModelFormat::Blender
    } else {
        PvModelFormat::Unknown
    };

    probe.format = fmt;
    if matches!(fmt, PvModelFormat::Assimp | PvModelFormat::Blender) {
        let label = format!("{} (.{ext})", ext.to_ascii_uppercase());
        set_c_string(&mut probe.format_label, &label);
    } else {
        set_c_string(&mut probe.format_label, format_label(fmt));
    }

    match fmt {
        PvModelFormat::Glb => {
            if head.len() < 12 {
                probe.status = PvStatus::CorruptFile;
                set_c_string(&mut probe.message, "Truncated GLB header (fewer than 12 bytes).");
                return probe;
            }
            let magic = u32::from_le_bytes([head[0], head[1], head[2], head[3]]);
            let version = u32::from_le_bytes([head[4], head[5], head[6], head[7]]);
            let declared_len = u32::from_le_bytes([head[8], head[9], head[10], head[11]]) as u64;
            if magic != GLB_MAGIC {
                probe.status = PvStatus::CorruptFile;
                set_c_string(&mut probe.message, "Invalid GLB magic signature.");
                return probe;
            }
            if version != 2 {
                probe.status = PvStatus::UnsupportedFormat;
                set_c_string(&mut probe.message, &format!("Unsupported GLB version {version}; only glTF 2.0 is supported."));
                return probe;
            }
            if declared_len > file_size {
                probe.status = PvStatus::CorruptFile;
                set_c_string(&mut probe.message, "GLB declared length exceeds actual file size.");
                return probe;
            }
            probe.is_supported = 1;
            probe.status = PvStatus::Ok;
            set_c_string(&mut probe.message, "Valid glTF 2.0 binary header.");
        }
        PvModelFormat::Gltf => {
            let trimmed_head = head.iter().position(|b| !b.is_ascii_whitespace()).map(|i| &head[i..]).unwrap_or(&[]);
            if !trimmed_head.starts_with(b"{") {
                probe.status = PvStatus::CorruptFile;
                set_c_string(&mut probe.message, "glTF file does not start with a JSON object.");
                return probe;
            }
            probe.is_supported = 1;
            probe.status = PvStatus::Ok;
            set_c_string(&mut probe.message, "Valid glTF 2.0 JSON header.");
        }
        PvModelFormat::Obj => {
            probe.is_supported = 1;
            probe.status = PvStatus::Ok;
            set_c_string(&mut probe.message, "Wavefront OBJ ready to load.");
        }
        PvModelFormat::StlBinary => {
            if file_size < 84 || head.len() < 84 {
                probe.status = PvStatus::CorruptFile;
                set_c_string(&mut probe.message, "Truncated binary STL header (fewer than 84 bytes).");
                return probe;
            }
            let tri_count = u32::from_le_bytes([head[80], head[81], head[82], head[83]]);
            if tri_count > STL_MAX_REASONABLE_TRIS {
                probe.status = PvStatus::CorruptFile;
                set_c_string(&mut probe.message, "Binary STL triangle count exceeds safety limit.");
                return probe;
            }
            let expected_size = 84u64.saturating_add((tri_count as u64).saturating_mul(50));
            if file_size < expected_size {
                probe.status = PvStatus::CorruptFile;
                set_c_string(&mut probe.message, "Binary STL file is shorter than declared triangle count.");
                return probe;
            }
            probe.expected_triangles_hint = tri_count;
            probe.is_supported = 1;
            probe.status = PvStatus::Ok;
            set_c_string(&mut probe.message, "Valid binary STL header.");
        }
        PvModelFormat::StlAscii => {
            probe.is_supported = 1;
            probe.status = PvStatus::Ok;
            set_c_string(&mut probe.message, "ASCII STL ready to load.");
        }
        PvModelFormat::Fbx => {
            probe.is_supported = 1;
            probe.status = PvStatus::Ok;
            set_c_string(&mut probe.message, "Autodesk FBX ready to load.");
        }
        PvModelFormat::Ply => {
            if !head.starts_with(b"ply") {
                probe.status = PvStatus::CorruptFile;
                set_c_string(&mut probe.message, "PLY file does not start with the 'ply' signature.");
                return probe;
            }
            probe.is_supported = 1;
            probe.status = PvStatus::Ok;
            set_c_string(&mut probe.message, "PLY ready to load.");
        }
        PvModelFormat::Assimp | PvModelFormat::Blender => {
            probe.is_supported = 1;
            probe.status = PvStatus::Ok;
            set_c_string(&mut probe.message, "Ready to load.");
        }
        PvModelFormat::Unknown => {
            probe.is_supported = 0;
            probe.status = PvStatus::UnsupportedFormat;
            set_c_string(&mut probe.message, "Unsupported file format. Supported: GLB, glTF, OBJ, STL, FBX, PLY, DAE, 3DS, 3MF, USD, BLEND and more.");
        }
    }

    probe
}

fn is_ascii_stl(head: &[u8], file_size: u64) -> bool {
    if head.len() >= 84 {
        let tri_count = u32::from_le_bytes([head[80], head[81], head[82], head[83]]);
        let expected_bin = 84u64.saturating_add((tri_count as u64).saturating_mul(50));
        // If file size exactly matches binary STL layout, treat as binary even if header starts with "solid".
        if expected_bin == file_size && tri_count > 0 {
            return false;
        }
    }
    // STL keywords are written in either case.
    let text = String::from_utf8_lossy(head).to_ascii_lowercase();
    let trimmed = text.trim_start();
    trimmed.starts_with("solid")
        // A long solid name can push "facet" past the header; binary data there has zero bytes.
        && (trimmed.contains("facet") || trimmed.contains("endsolid") || head.len() < 84 || !head.contains(&0))
}

#[no_mangle]
pub extern "C" fn pv_core_version() -> *const c_char {
    concat!("0.1.0", "\0").as_ptr() as *const c_char
}

#[no_mangle]
pub extern "C" fn pv_probe_file(utf8_path: *const c_char) -> PvFileProbe {
    if utf8_path.is_null() {
        return PvFileProbe {
            status: PvStatus::InvalidArgument,
            format: PvModelFormat::Unknown,
            file_size_bytes: 0,
            expected_triangles_hint: 0,
            is_supported: 0,
            canonical_path: ptr::null_mut(),
            format_label: to_c_string("Unknown"),
            message: to_c_string("Null path pointer passed to pv_probe_file."),
        };
    }
    let c_str = unsafe { CStr::from_ptr(utf8_path) };
    match c_str.to_str() {
        Ok(s) => probe_path_internal(s),
        Err(_) => PvFileProbe {
            status: PvStatus::InvalidArgument,
            format: PvModelFormat::Unknown,
            file_size_bytes: 0,
            expected_triangles_hint: 0,
            is_supported: 0,
            canonical_path: ptr::null_mut(),
            format_label: to_c_string("Unknown"),
            message: to_c_string("Path is not valid UTF-8."),
        },
    }
}

#[no_mangle]
pub unsafe extern "C" fn pv_file_probe_free(probe: *mut PvFileProbe) {
    if probe.is_null() {
        return;
    }
    let p = &mut *probe;
    pv_string_free(p.canonical_path);
    pv_string_free(p.format_label);
    pv_string_free(p.message);
    p.canonical_path = ptr::null_mut();
    p.format_label = ptr::null_mut();
    p.message = ptr::null_mut();
}

#[no_mangle]
pub unsafe extern "C" fn pv_string_free(ptr: *mut c_char) {
    if !ptr.is_null() {
        drop(CString::from_raw(ptr));
    }
}

#[no_mangle]
pub extern "C" fn pv_generation_next() -> u64 {
    GENERATION_COUNTER.fetch_add(1, Ordering::SeqCst) + 1
}

#[no_mangle]
pub extern "C" fn pv_generation_current() -> u64 {
    GENERATION_COUNTER.load(Ordering::SeqCst)
}

#[no_mangle]
pub extern "C" fn pv_recent_add(utf8_path: *const c_char) {
    if utf8_path.is_null() {
        return;
    }
    let Ok(s) = unsafe { CStr::from_ptr(utf8_path) }.to_str() else {
        return;
    };
    let trimmed = s.trim();
    if trimmed.is_empty() {
        return;
    }
    let mut store = recent_store().lock().unwrap_or_else(|e| e.into_inner());
    store.retain(|item| !item.eq_ignore_ascii_case(trimmed));
    store.insert(0, trimmed.to_string());
    store.truncate(MAX_RECENT_FILES);
}

#[no_mangle]
pub extern "C" fn pv_recent_clear() {
    let mut store = recent_store().lock().unwrap_or_else(|e| e.into_inner());
    store.clear();
}

#[no_mangle]
pub extern "C" fn pv_recent_count() -> usize {
    let store = recent_store().lock().unwrap_or_else(|e| e.into_inner());
    store.len()
}

#[no_mangle]
pub extern "C" fn pv_recent_get(index: usize) -> *mut c_char {
    let store = recent_store().lock().unwrap_or_else(|e| e.into_inner());
    store.get(index).map(|s| to_c_string(s)).unwrap_or(ptr::null_mut())
}

pub fn format_bytes_rust(bytes: u64) -> String {
    const KB: f64 = 1024.0;
    const MB: f64 = KB * 1024.0;
    const GB: f64 = MB * 1024.0;
    let b = bytes as f64;
    if bytes < 1024 {
        format!("{bytes} B")
    } else if b < MB {
        format!("{:.1} KB", b / KB)
    } else if b < GB {
        format!("{:.2} MB", b / MB)
    } else {
        format!("{:.2} GB", b / GB)
    }
}

#[no_mangle]
pub extern "C" fn pv_format_bytes(bytes: u64) -> *mut c_char {
    to_c_string(&format_bytes_rust(bytes))
}

fn resolve_relative_path_safe(base_dir: &str, rel: &str) -> String {
    let rel_clean = rel.trim().replace('\\', "/");
    if rel_clean.is_empty() {
        return String::new();
    }
    // Reject absolute paths, Windows drive prefixes (e.g., C:...), and UNC paths.
    let rel_path = Path::new(&rel_clean);
    if rel_path.is_absolute()
        || rel_clean.starts_with('/')
        || (rel_clean.len() >= 2 && rel_clean.as_bytes()[1] == b':')
    {
        return String::new();
    }
    // Normalize relative components and reject any ".." that escapes the base directory.
    let mut normalized: Vec<&str> = Vec::new();
    for part in rel_clean.split('/') {
        if part.is_empty() || part == "." {
            continue;
        }
        if part == ".." {
            if normalized.pop().is_none() {
                return String::new();
            }
        } else {
            normalized.push(part);
        }
    }
    if normalized.is_empty() {
        return String::new();
    }
    let rel_norm = normalized.join("/");
    let base_trimmed = base_dir.trim();
    if base_trimmed.is_empty() {
        return rel_norm;
    }
    let joined: PathBuf = Path::new(base_trimmed).join(rel_norm);
    joined.to_string_lossy().replace('\\', "/")
}

#[no_mangle]
pub extern "C" fn pv_resolve_relative_path(
    base_dir_utf8: *const c_char,
    rel_utf8: *const c_char,
) -> *mut c_char {
    if rel_utf8.is_null() {
        return to_c_string("");
    }
    let rel = unsafe { CStr::from_ptr(rel_utf8) }.to_string_lossy();
    let base = if base_dir_utf8.is_null() {
        std::borrow::Cow::Borrowed("")
    } else {
        unsafe { CStr::from_ptr(base_dir_utf8) }.to_string_lossy()
    };
    to_c_string(&resolve_relative_path_safe(&base, &rel))
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::Write;
    use std::time::{SystemTime, UNIX_EPOCH};

    fn temp_file(name: &str, bytes: &[u8]) -> PathBuf {
        let nanos = SystemTime::now().duration_since(UNIX_EPOCH).unwrap().as_nanos();
        let path = std::env::temp_dir().join(format!("pv_core_test_{nanos}_{name}"));
        let mut f = File::create(&path).unwrap();
        f.write_all(bytes).unwrap();
        path
    }

    #[test]
    fn format_bytes_outputs_expected_units() {
        assert_eq!(format_bytes_rust(512), "512 B");
        assert_eq!(format_bytes_rust(2048), "2.0 KB");
        assert_eq!(format_bytes_rust(1024 * 1024 * 3 / 2), "1.50 MB");
    }

    #[test]
    fn probe_missing_file() {
        let mut p = probe_path_internal("nonexistent_file_123456.obj");
        assert_eq!(p.status, PvStatus::FileNotFound);
        assert_eq!(p.is_supported, 0);
        unsafe { pv_file_probe_free(&mut p) };
    }

    #[test]
    fn probe_empty_file() {
        let path = temp_file("empty.obj", b"");
        let mut p = probe_path_internal(path.to_str().unwrap());
        assert_eq!(p.status, PvStatus::CorruptFile);
        let _ = fs::remove_file(path);
        unsafe { pv_file_probe_free(&mut p) };
    }

    #[test]
    fn probe_ascii_stl_with_long_solid_name() {
        // The first "facet" lies past the 256 bytes the probe reads.
        let data = format!("solid {}\nfacet normal 0 0 1\nendsolid\n", "n".repeat(300));
        let path = temp_file("longname.stl", data.as_bytes());
        let mut p = probe_path_internal(path.to_str().unwrap());
        assert_eq!(p.status, PvStatus::Ok);
        assert_eq!(p.format, PvModelFormat::StlAscii);
        let _ = fs::remove_file(path);
        unsafe { pv_file_probe_free(&mut p) };
    }

    #[test]
    fn probe_upper_case_ascii_stl() {
        let path = temp_file("upper.stl", b"SOLID A\nFACET NORMAL 0 0 1\nENDSOLID A\n");
        let mut p = probe_path_internal(path.to_str().unwrap());
        assert_eq!(p.format, PvModelFormat::StlAscii);
        let _ = fs::remove_file(path);
        unsafe { pv_file_probe_free(&mut p) };
    }

    #[test]
    fn probe_valid_binary_stl() {
        let mut data = vec![0u8; 80];
        data.extend_from_slice(&1u32.to_le_bytes()); // 1 triangle
        data.extend_from_slice(&[0u8; 50]);
        let path = temp_file("tri.stl", &data);
        let mut p = probe_path_internal(path.to_str().unwrap());
        assert_eq!(p.status, PvStatus::Ok);
        assert_eq!(p.format, PvModelFormat::StlBinary);
        assert_eq!(p.expected_triangles_hint, 1);
        assert_eq!(p.is_supported, 1);
        let _ = fs::remove_file(path);
        unsafe { pv_file_probe_free(&mut p) };
    }

    #[test]
    fn probe_truncated_binary_stl() {
        let mut data = vec![0u8; 80];
        data.extend_from_slice(&5u32.to_le_bytes()); // Claims 5 tris, has 0
        let path = temp_file("bad.stl", &data);
        let mut p = probe_path_internal(path.to_str().unwrap());
        assert_eq!(p.status, PvStatus::CorruptFile);
        let _ = fs::remove_file(path);
        unsafe { pv_file_probe_free(&mut p) };
    }

    #[test]
    fn probe_valid_glb_header() {
        let mut data = Vec::new();
        data.extend_from_slice(&GLB_MAGIC.to_le_bytes());
        data.extend_from_slice(&2u32.to_le_bytes());
        data.extend_from_slice(&12u32.to_le_bytes());
        let path = temp_file("mini.glb", &data);
        let mut p = probe_path_internal(path.to_str().unwrap());
        assert_eq!(p.status, PvStatus::Ok);
        assert_eq!(p.format, PvModelFormat::Glb);
        assert_eq!(p.is_supported, 1);
        let _ = fs::remove_file(path);
        unsafe { pv_file_probe_free(&mut p) };
    }

    #[test]
    fn probe_fbx_is_supported() {
        let path = temp_file("sample.fbx", b"Kaydara FBX Binary  \0\x1a\0");
        let mut p = probe_path_internal(path.to_str().unwrap());
        assert_eq!(p.status, PvStatus::Ok);
        assert_eq!(p.format, PvModelFormat::Fbx);
        assert_eq!(p.is_supported, 1);
        let _ = fs::remove_file(path);
        unsafe { pv_file_probe_free(&mut p) };
    }

    #[test]
    fn generation_monotonic() {
        let a = pv_generation_next();
        let b = pv_generation_next();
        assert!(b > a);
        assert_eq!(pv_generation_current(), b);
    }

    #[test]
    fn recent_files_deduplicate_and_cap() {
        pv_recent_clear();
        for i in 0..15 {
            let s = CString::new(format!("model_{i}.obj")).unwrap();
            pv_recent_add(s.as_ptr());
        }
        assert_eq!(pv_recent_count(), MAX_RECENT_FILES);
        let dup = CString::new("model_12.obj").unwrap();
        pv_recent_add(dup.as_ptr());
        let first_ptr = pv_recent_get(0);
        let first = unsafe { CStr::from_ptr(first_ptr) }.to_string_lossy().to_string();
        unsafe { pv_string_free(first_ptr) };
        assert_eq!(first, "model_12.obj");
        pv_recent_clear();
        assert_eq!(pv_recent_count(), 0);
    }

    #[test]
    fn probe_keeps_network_paths_openable() {
        let path = temp_file("share.obj", b"v 0 0 0\n");
        let local = path.to_str().unwrap();
        // The administrative share is not reachable on every machine; skip there.
        let unc = format!(r"\\localhost\{}${}", &local[..1], &local[2..]);
        if Path::new(&unc).is_file() {
            let mut p = probe_path_internal(&unc);
            let canonical = unsafe { CStr::from_ptr(p.canonical_path) }.to_str().unwrap().to_string();
            assert!(Path::new(&canonical).is_file(), "canonical path does not open: {canonical}");
            unsafe { pv_file_probe_free(&mut p) };
        } else {
            println!("skipped: {unc} is not reachable");
        }
        let _ = fs::remove_file(path);
    }

    #[test]
    fn resolve_relative_path_blocks_traversal_and_absolute() {
        assert_eq!(resolve_relative_path_safe("C:/models", "tex/diffuse.png"), "C:/models/tex/diffuse.png");
        assert_eq!(resolve_relative_path_safe("C:/models", "tex/../diffuse.png"), "C:/models/diffuse.png");
        assert_eq!(resolve_relative_path_safe("C:/models", "../secret.png"), "");
        assert_eq!(resolve_relative_path_safe("C:/models", "tex/../../secret.png"), "");
        assert_eq!(resolve_relative_path_safe("C:/models", "C:/Windows/win.ini"), "");
        assert_eq!(resolve_relative_path_safe("C:/models", "/etc/passwd"), "");
        assert_eq!(resolve_relative_path_safe("C:/models", ""), "");
    }
}
