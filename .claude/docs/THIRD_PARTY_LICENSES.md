# Third-Party Attribution & License Register

PrismView maintains strict license hygiene. **This repository contains Blender source code, mostly GPL-2.0-or-later**, under `third_party/blender/`. The current CMake files do not compile or link it.

## Vendored Third-Party Files

| File | Project | Source | License | License File | Modifications |
|---|---|---|---|---|---|
| `third_party/cgltf.h` | cgltf (v1.14) | https://github.com/jkuhlmann/cgltf | MIT | `third_party/LICENSE.cgltf` | None (unmodified) |
| `third_party/stb_image.h` | stb_image | https://github.com/nothings/stb | MIT / Public Domain (dual) | `third_party/LICENSE.stb_image` | None (unmodified) |
| `third_party/ufbx.h`, `third_party/ufbx.c` | ufbx | https://github.com/ufbx/ufbx | MIT / Public Domain (dual) | `third_party/LICENSE.ufbx` | Not recorded |
| `third_party/draco/` (`src/`, `cmake/`) | Google Draco 1.5.9 (commit `5546288`) | https://github.com/google/draco | Apache-2.0 | `third_party/draco/LICENSE` | None (unmodified; tests, docs and bindings left out) |
| `third_party/assimp/` (`code/`, `include/`, `contrib/`) | Assimp 6.0.6 (release source archive) | https://github.com/assimp/assimp | BSD-3-Clause (bundled `contrib/` libraries keep their own) | `third_party/assimp/LICENSE` | None (unmodified; tests, tools, samples, docs, `contrib/draco` and `contrib/googletest` left out) |
| `third_party/blender/` (partial tree: `extern/`, `intern/`, `source/`) | Blender | https://github.com/blender/blender | Per-file SPDX: mostly GPL-2.0-or-later; also Apache-2.0, BSD-2-Clause, BSD-3-Clause, MIT, Zlib | Per-file headers; some `extern/` folders have their own. No GPL licence text is included | Upstream version and modifications not recorded |

Distributing this repository, including the Blender folder, means meeting the GPL terms for that code (include the licence text, keep the notices). Linking any of it into PrismView would put the combined program under the GPL.

## Linked External Frameworks

| Framework | License | Integration Boundary |
|---|---|---|
| Qt 6.12.1 (MSVC) | LGPL-3.0 (dynamic linking) | Linked dynamically as system framework; no Qt source modified |

## Reference Implementations Researched

| Project | Component | License | How Used |
|---|---|---|---|
| Blender (`blender/blender`) | Core C/C++ (`blenlib`, `bmesh`, `makesdna`) | GPL-2.0-or-later | Architectural study. Source is vendored in `third_party/blender/` but not used by the build. |
| Blender (`blender/blender`) | `io_scene_gltf2` | Apache-2.0 | Conceptual reference for glTF Y-up convention, split normals, and PBR metallic-roughness semantics. No code copied into PrismView sources. |
