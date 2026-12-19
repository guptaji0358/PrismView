# Third-Party Attribution & License Register

PrismView maintains strict license hygiene. **No GPL source code from Blender is copied into this repository.**

## Vendored Third-Party Files

| File | Project | Source | License | License File | Modifications |
|---|---|---|---|---|---|
| `third_party/cgltf.h` | cgltf (v1.14) | https://github.com/jkuhlmann/cgltf | MIT | `third_party/LICENSE.cgltf` | None (unmodified) |
| `third_party/stb_image.h` | stb_image | https://github.com/nothings/stb | MIT / Public Domain (dual) | `third_party/LICENSE.stb_image` | None (unmodified) |

## Linked External Frameworks

| Framework | License | Integration Boundary |
|---|---|---|
| Qt 6.12.1 (MinGW) | LGPL-3.0 (dynamic linking) | Linked dynamically as system framework; no Qt source modified |

## Reference Implementations Researched (Not Copied)

| Project | Component | License | How Used |
|---|---|---|---|
| Blender (`blender/blender`) | Core C/C++ (`blenlib`, `bmesh`, `makesdna`) | GPL-2.0-or-later | Architectural study only. **Zero code copied.** |
| Blender (`blender/blender`) | `io_scene_gltf2` | Apache-2.0 | Conceptual reference for glTF Y-up convention, split normals, and PBR metallic-roughness semantics. **Zero code copied.** |
