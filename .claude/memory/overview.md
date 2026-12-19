# Project Overview — PrismView

## Purpose

**PrismView** (`v0.1.0`) is a lightweight, native Windows desktop **3D model viewer** built with Rust, C++17, Qt 6/QML, OpenGL 3.3 Core, and Python (tooling/tests).

## Strict Scope Boundary

- **Viewer only:** viewing, inspecting (read-only), and playing animations.
- **Explicitly excluded:** mesh editing, sculpting, vertex/face editing, UV editing, rigging, geometry repair that modifies source assets, and model export.
- Source asset files are never modified.

## Implemented & Verified Capabilities (v0.1.0)

- **Model loading:**
  - `GLB` (`.glb`, glTF 2.0 binary) via `cgltf.h` v1.14 + `stb_image.h`.
  - `glTF` (`.gltf`, glTF 2.0 JSON) via `cgltf.h` v1.14 + `stb_image.h`.
  - `OBJ` (`.obj` + `.mtl`) via custom C++ parser (n-gon fan triangulation, missing-texture warnings).
  - `STL` (`.stl`, binary & ASCII) via custom C++ parser with normal fallback.
- **Viewport & camera:** Orbit, pan, zoom, reset, fit to bounds, 6 presets (Iso, Front, Back, Left, Right, Top), perspective/orthographic toggle, grid, RGB axes, 4 background presets, drag-and-drop loading.
- **Rendering:** PBR metallic-roughness shader (Cook-Torrance GGX, 3-point studio lighting, hemisphere ambient, base color / normal / metallic-roughness maps), Solid Clay, Wireframe.
- **Animation:** glTF node TRS animation discovery, play/pause/stop, timeline scrubber, speed (0.25×–2.0×), loop toggle, clip selector.
- **Read-only inspection:** Format label, file size, vertex/triangle/mesh/material/texture counts, bounding box min/max, dimensions, texture summary, warnings, in-memory recent files.
- **UI:** Dark studio Qt 6/QML window with collapsible right inspector, toolbar, bottom animation bar, loading overlay, empty state, and dismissible error banner.
- **Reference sample:** Built-in procedural test cube (`loadReferenceCube()`).

## Planned (Not Implemented)

- `FBX` (`.fbx`) import via `ufbx` (currently recognized by `pv_core` and reported as planned).
- Directional shadow mapping and equirectangular HDR IBL.
- GPU skeletal skinning (`JOINTS_0` / `WEIGHTS_0`) and morph targets.
- Precomputed MikkTSpace vertex tangents.
- Persistent settings / recent files (`%APPDATA%`) and `windeployqt.exe` installer packaging.

Authoritative docs: [../docs/README.md](../docs/README.md), [../docs/ROADMAP.md](../docs/ROADMAP.md).
