# Project Overview — PrismView

## Purpose

**PrismView** (`v0.1.0`) is a lightweight, native Windows desktop **3D model viewer** built with Rust, C++17, Qt 6/QML, OpenGL 3.3 Core, and Python (tooling/tests).

## Strict Scope Boundary

- **Viewer only:** viewing, inspecting (read-only), and playing animations.
- **Explicitly excluded:** mesh editing, sculpting, vertex/face editing, UV editing, rigging, geometry repair that modifies source assets, and model export.
- Source asset files are never modified.

## Implemented & Verified Capabilities

- **Model loading:**
  - `GLB` (`.glb`, glTF 2.0 binary) via `cgltf.h` v1.14 + `stb_image.h`.
  - `glTF` (`.gltf`, glTF 2.0 JSON) via `cgltf.h` v1.14 + `stb_image.h`.
  - `OBJ` (`.obj` + `.mtl`) via custom C++ parser (n-gon fan triangulation, missing-texture warnings).
  - `STL` (`.stl`, binary & ASCII) via custom C++ parser with normal fallback.
  - `FBX` (`.fbx`): clean `FbxLoader` stub (`engine/include/FbxLoader.h`); `pv_core` honestly reports `PV_STATUS_PLANNED_FORMAT` until `ufbx` is vendored locally.
- **Viewport, camera & capture:** Orbit, pan, zoom, reset, fit to bounds, 7 presets (Iso, Front, Back, Left, Right, Top, Bottom), perspective/orthographic toggle, interactive corner Orientation Gizmo, turntable auto-rotate (auto-pauses on drag), grid, RGB axes, 4 background presets, drag-and-drop loading, PNG screenshot capture (file save + clipboard, optional transparent background).
- **Rendering & lighting:** PBR metallic-roughness shader (Cook-Torrance GGX, `alphaMode` Opaque/Mask/Blend, `KHR_materials_emissive_strength`, dynamic lighting rig rotation + exposure + 3 presets: Neutral/Rim/Hard Key, soft ground contact shadow, equirectangular `.hdr` IBL via `stbi_loadf` with intensity/rotation/skybox backdrop), Solid Clay, Wireframe, independent Wireframe Overlay, and debug channels (Normals, Roughness, Metallic, UV Checker).
- **Animation & deformation:** glTF node TRS animation, GPU skeletal skinning (`JOINTS_0`/`WEIGHTS_0`, max 64 joints), glTF morph targets (blend shapes with animated weights + view-only slider preview), play/pause/stop, prev/next frame step, A-B loop range, frame/FPS readout, speed (0.25x–2.0x), loop toggle, clip selector.
- **Read-only inspection & UX:** Format label, file size, vertex/triangle/mesh/material/texture counts, bounding-box overlay with `m`/`cm`/`mm` unit readout, per-part visibility popover, texture summary, warnings, persisted `QSettings` INI state & recent files (max 10, deduplicated, `%APPDATA%\PrismView\PrismView.ini`), live theme switcher (`prism_dark`, `midnight_amber`, `prism_light`).
- **Packaging:** Portable Windows bundle script (`scripts/package_windows.ps1`) via `windeployqt.exe` -> `dist/PrismView/`.
- **Reference sample:** Built-in procedural test cube (`loadReferenceCube()`).

## Planned (Not Implemented)

- `FBX` (`.fbx`) import via `ufbx` (`third_party/ufbx.h` + `third_party/ufbx.c` unavailable offline during implementation).
- Hardware directional shadow mapping (currently uses soft contact/projected ground shadow plane).
- Precomputed MikkTSpace vertex tangents (currently uses derivative cotangent-frame TBN).
- Skin joint palettes above 64 joints.

Authoritative docs: [../docs/README.md](../docs/README.md), [../docs/ROADMAP.md](../docs/ROADMAP.md).
