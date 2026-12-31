# Roadmap — PrismView

## Phase 0 — Foundation (Completed in v0.1.0)
- [x] Windows toolchain audit (Rust MSVC + Qt 6.12.0 msvc2022_64 + CMake + Ninja + Python).
- [x] Blender architectural & licensing research.
- [x] Rust `cdylib` (`pv_core.dll`) ↔ C++ C ABI bridge.
- [x] C++17 OpenGL 3.3 Core PBR renderer + QML dark studio desktop UI.
- [x] GLB, glTF 2.0, OBJ/MTL, STL (binary & ASCII) loading.
- [x] Basic glTF node TRS animation discovery & playback.
- [x] Read-only model inspector & explicit GPU cleanup on close.
- [x] Automated Rust, C++, and Python smoke tests.

## Phase 1 — Format & Rendering Quality
- [x] Soft ground contact/projected shadow plane & dynamic 3-point lighting rig (exposure EV, azimuth/elevation).
- [x] Equirectangular `.hdr` IBL environment lighting (`stbi_loadf_from_memory`, `GL_RGBA16F` mip chain, optional skybox).
- [x] Live JSON → Python → C/QML theme pipeline (`prism_dark`, `prism_light`, `midnight_amber`), turntable, wireframe overlay, orientation gizmo, and screenshots.
- [x] Integrate `ufbx` (MIT/PD) for Autodesk FBX (`.fbx`) viewing (`third_party/ufbx.h`, `third_party/ufbx.c`, `FbxLoader.cpp`).
- [x] Directional shadow mapping (PCF soft shadows, 2048×2048 depth FBO + 16-tap rotated Vogel disk on key light).
- [x] Precomputed vertex tangents (MikkTSpace-compatible `computeMeshTangents` with Gram-Schmidt orthogonalization, handedness `w`, and `dFdx`/`dFdy` fallback).

## Phase 2 — Animation & Inspection Depth
- [x] GPU skeletal skinning (`JOINTS_0` / `WEIGHTS_0` / inverse bind matrices, packed `GL_RGBA32F` joint palette texture removing the 128-joint limit).
- [x] Morph target (blend shape) playback (`POSITION`/`NORMAL` deltas, animated weights, slider overrides).
- [x] Per-mesh/node visibility toggles (read-only view state, ancestor-aware).
- [x] Bounding box wireframe overlay toggle & unit system selector (`m` / `cm` / `mm`).
- [x] Animation frame stepping & A–B loop range controls.

## Phase 3 — Desktop Polish, Hardening & Packaging
- [x] Persistent settings & recent files (`QSettings` INI in `%APPDATA%\PrismView\PrismView.ini`).
- [x] Portable Windows bundle via `scripts/PowerShell/package_windows.ps1` (`windeployqt.exe` + MSVC runtime DLLs).
- [x] Input safety hardening (`pv_resolve_relative_path` traversal/absolute-path guard; `INT_MAX` and HDR 256 MiB guards).
- [x] CI workflow scaffold (`.github/workflows/ci.yml`).
- [x] Configure Git remote repository & verify CI run.
- [ ] Windows installer / code signing.
- [x] Large-asset visual QA and progressive texture upload (CPU/GPU memory telemetry & frame-time hooks implemented via `SceneStats::estimatedCpuMemoryBytes`, `Renderer::estimatedGpuMemoryBytes`, `Renderer::lastFrameMs`; visually verified across `DamagedHelmet.glb`, `NormalTangentMirrorTest.glb`, `CesiumMan.glb`, `AnimatedMorphCube.glb`, `shadow_anim_test.glb`, `large_progressive_test.glb`, and `Claude Starburst Face-20261217-190343.glb`).
