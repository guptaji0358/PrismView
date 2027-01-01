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
  - Draco-compressed glTF geometry (`KHR_draco_mesh_compression`, Draco 1.5.9).
  - `PLY` (`.ply`, ASCII and binary little-endian) via the converter's reader; triangles only, vertex colours not shown.
  - `FBX` (`.fbx`) via vendored `ufbx` (`third_party/ufbx.h`, `third_party/ufbx.c`, `scripts/Cpp/src/FbxLoader.cpp`) including baked keyframe node animation.
  - Assimp 6.0.6 (vendored): `dae 3ds 3mf ac amf ase b3d cob dxf hmp ifc iqm irr irrmesh lwo lws md2 md3 md5mesh mdc mdl ms3d ndo nff off pmx q3o q3s sib smd ter x x3d xgl zgl`; no vertex colours or morph animation.
  - Through an installed Blender: `blend usd usda usdc usdz abc` (`BlenderExport.cpp`, GLB in between).
- **Viewport, camera & capture:** Orbit, pan, zoom, reset, fit to bounds, 7 presets (Iso, Front, Back, Left, Right, Top, Bottom), perspective/orthographic toggle, interactive corner Orientation Gizmo, turntable auto-rotate (auto-pauses on drag), grid, RGB axes, 4 background presets, drag-and-drop loading, PNG screenshot capture (file save + clipboard, optional transparent background).
- **Rendering & lighting:** PBR metallic-roughness shader (Cook-Torrance GGX, `alphaMode` Opaque/Mask/Blend, `KHR_materials_emissive_strength`, dynamic lighting rig rotation + exposure + 3 presets: Neutral/Rim/Hard Key, 2048×2048 directional PCF shadow map, soft ground contact shadow, precomputed vertex tangents with cotangent-frame fallback, equirectangular `.hdr` IBL via `stbi_loadf` with intensity/rotation/skybox backdrop), Solid Clay, Wireframe, independent Wireframe Overlay, and debug channels (Normals, Roughness, Metallic, UV Checker).
- **Animation & deformation:** glTF/FBX node TRS animation, GPU skeletal skinning (`JOINTS_0`/`WEIGHTS_0`, `GL_RGBA32F` joint palette texture removing the 128-joint cap), glTF morph targets (blend shapes with animated weights + view-only slider preview), play/pause/stop, prev/next frame step, A-B loop range, frame/FPS readout, speed (0.25x–2.0x), loop toggle, clip selector.
- **Title-bar actions:** open, recent files, reload, close, previous/next model in the folder (natural name order, wraps), show in Explorer, copy path, save/copy screenshot, full screen, inspector, shortcut help; each has a shortcut.
- **Inspection tools:** point-to-point measure (`M`, surface picking on the posed mesh, inspector units), section plane along X/Y/Z with flip (toolbar), auto-reload when the open file changes (keeps camera and cut; inspector toggle).
- **Read-only inspection & UX:** Format label, file size, vertex/triangle/mesh/material/texture counts, bounding-box overlay with `m`/`cm`/`mm` unit readout, per-part visibility popover (virtualized list; `nodeVisibility` follows `modelChanged`, hide/show follows `hiddenNodesChanged`), texture summary, warnings, persisted `QSettings` INI state & recent files (max 10, deduplicated, `%APPDATA%\PrismView\PrismView.ini`), live theme switcher (`prism_dark`, `midnight_amber`, `prism_light`).
- **Packaging:** Portable Windows bundle script (`scripts/PowerShell/package_windows.ps1`) via `windeployqt.exe` -> `out/dist/PrismView/`.
- **Reference sample:** Built-in procedural test cube (`loadReferenceCube()`).

## Planned (Not Implemented)

- Windows installer / code signing.
- Meshopt-compressed glTF (reported as unsupported).

Authoritative docs: [../docs/README.md](../docs/README.md), [../docs/ROADMAP.md](../docs/ROADMAP.md).

## Converter

The app also has a mesh converter window that writes new files (OBJ, glTF, GLB, FBX, DAE, 3DS, 3MF, X3D, STL, PLY; USD, Alembic, BLEND through Blender). The viewer itself stays read-only. See [modules.md](modules.md).
