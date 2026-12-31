# PrismView — Native 3D Model Viewer

PrismView is a lightweight, native Windows desktop **3D model viewer** built with **Rust + C++17 + Qt 6/QML + OpenGL 3.3 Core + Python**.

It is designed strictly for **viewing, inspecting, and playing** 3D models — not for modeling, sculpting, or editing assets.

## Current Status (v0.1.0)

### Implemented & Tested
- **Native Windows Desktop UI** (Qt 6.12 / QML, dark studio theme, collapsible inspector, keyboard shortcuts, drag-and-drop).
- **Rust Core Library (`pv_core`)** connected via a clean C ABI (`pv_core.dll`):
  - Magic-byte and extension format detection.
  - Header sanity validation (GLB magic/version/length, binary STL size vs triangle count).
  - Monotonic lifecycle generation tokens for safe async load cancellation.
  - Deduplicated in-memory recent files list.
  - Safe relative texture path resolution & byte-size formatting.
- **OpenGL 3.3 Core Renderer (`pv_engine`)**:
  - PBR metallic-roughness shading (Cook-Torrance GGX, Schlick Fresnel, 3-point studio lighting, hemisphere ambient).
  - Solid clay shading and wireframe visualization.
  - Base color, normal map (derivative TBN), and metallic-roughness texture support.
  - Ground grid and RGB coordinate axes.
  - Configurable background presets (Dark Studio, Slate, Midnight, Light Studio).
  - Explicit GPU resource cleanup (`glDeleteBuffers`, `glDeleteVertexArrays`, `glDeleteTextures`) on model close.
- **Camera System**: Orbit, pan, zoom, reset, fit to model bounds, 6 presets (Iso, Front, Back, Left, Right, Top), perspective & orthographic projection.
- **Model Formats (Implemented)**:
  - **GLB** (`.glb`, glTF 2.0 binary) via `cgltf` + `stb_image`.
  - **glTF** (`.gltf`, glTF 2.0 JSON) via `cgltf` + `stb_image`.
  - **OBJ** (`.obj` + `.mtl`) custom C++ parser with n-gon fan triangulation and graceful missing-texture warnings.
  - **STL** (`.stl`, binary and ASCII) custom C++ parser with normal fallback.
  - **DAE, 3DS, 3MF, OFF, X, X3D, LWO, MD2/MD3/MD5, IFC, DXF and more** through Assimp; **.blend, USD and Alembic** through an installed Blender.
- **Animation**: Discovery, play/pause, stop, timeline scrubber, speed control (0.25x–2.0x), loop toggle, clip selection for glTF/GLB node TRS animations.
- **Read-Only Inspection**: Vertex/triangle/mesh/material/texture counts, bounding box min/max, dimensions, file size, format label, texture summary, warnings.

### Planned (Not Yet Implemented)
- **FBX** (`.fbx`) import via `ufbx` (currently recognized by `pv_core` and reported honestly as planned).
- Skeletal GPU skinning & morph targets.
- Shadow mapping & HDR IBL environment maps.
- Persistent recent-files/settings storage.

## Quick Start

```powershell
# Build Rust core + C++/Qt6 app + run all automated tests
.\scripts\PowerShell\build.ps1 -RunTests

# Run the viewer
.\out\build\bin\PrismView.exe
```

See [BUILD.md](BUILD.md) for full toolchain requirements and [ARCHITECTURE.md](ARCHITECTURE.md) for design details.
