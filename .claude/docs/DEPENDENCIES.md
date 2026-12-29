# Dependencies — PrismView

## Runtime & Build Dependencies

| Dependency | Version | Purpose | License |
|---|---|---|---|
| Rust `std` | 1.100.0 | Core library (`pv_core`) — zero external crates | MIT OR Apache-2.0 |
| Qt 6 (Core, Gui, Qml, Quick, QuickControls2, OpenGL, Concurrent) | 6.12.0 | Native desktop UI, OpenGL FBO integration, async workers | LGPL-3.0 / Commercial |
| `cgltf.h` | v1.14 | Single-header glTF 2.0 & GLB parser | MIT |
| `stb_image.h` | master (vendored) | Single-header image decoder (PNG, JPG, TGA, BMP, etc.) | MIT OR Public Domain |

## Development / Test Dependencies

| Dependency | Version | Purpose |
|---|---|---|
| CMake | 3.30.5 | Build configuration |
| Ninja | 1.13.x | Parallel build generator |
| MSVC (Visual Studio 2026) | 14.52 | C/C++ compiler for the `msvc2022_64` Qt kit |
| Python | 3.13.15 | Test asset generator & smoke test orchestration |
| pytest | 9.1.1 | Automated smoke tests |

## Explicitly Evaluated & Deferred

| Library | Format | License | Status |
|---|---|---|---|
| `ufbx` | Autodesk FBX (`.fbx`) | MIT OR Public Domain | Planned for Phase 2 (lightweight replacement for Autodesk FBX SDK) |
| `tinyobjloader` | Wavefront OBJ | MIT | Deferred; custom C++ OBJ/MTL parser meets current scope |
| `assimp` | Multi-format | BSD-3-Clause | Deferred; heavier build footprint than single-header loaders |
