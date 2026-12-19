# Roadmap — PrismView

## Phase 0 — Foundation (Completed in v0.1.0)
- [x] Windows toolchain audit (Rust GNU + Qt 6.12.1 MinGW + CMake + Ninja + Python).
- [x] Blender architectural & licensing research.
- [x] Rust `cdylib` (`pv_core.dll`) ↔ C++ C ABI bridge.
- [x] C++17 OpenGL 3.3 Core PBR renderer + QML dark studio desktop UI.
- [x] GLB, glTF 2.0, OBJ/MTL, STL (binary & ASCII) loading.
- [x] Basic glTF node TRS animation discovery & playback.
- [x] Read-only model inspector & explicit GPU cleanup on close.
- [x] Automated Rust, C++, and Python smoke tests.

## Phase 1 — Format & Rendering Quality
- [ ] Integrate `ufbx` (MIT/PD) for Autodesk FBX (`.fbx`) viewing.
- [ ] Directional shadow mapping (PCF soft shadows) and optional ground contact plane.
- [ ] Procedural / HDR equirectangular IBL environment lighting.
- [ ] Precomputed vertex tangents (MikkTSpace-compatible) for normal maps.

## Phase 2 — Animation & Inspection Depth
- [ ] GPU skeletal skinning (`JOINTS_0` / `WEIGHTS_0` / inverse bind matrices).
- [ ] Morph target (blend shape) playback.
- [ ] Per-mesh/material visibility toggles (read-only view state).
- [ ] Bounding box wireframe overlay toggle.

## Phase 3 — Desktop Polish & Packaging
- [ ] Persistent settings & recent files (`QSettings` / JSON in `%APPDATA%`).
- [ ] Windows installer / portable package via `windeployqt.exe`.
- [ ] Large-asset profiling, memory telemetry, and progressive texture upload.
