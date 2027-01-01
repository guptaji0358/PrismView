# bugsmith report — 2027-01-01

Status: **INCOMPLETE** (coverage is partial; no independent second review).
Base commit: the bugsmith skill commit on `master`.

## Fixed

| ID | Severity | Bug | Fix | Verification |
|---|---|---|---|---|
| F1 | Low | An ASCII STL whose first `facet` lies past byte 256 (long `solid` name) was rejected as a corrupt binary STL. | `scripts/Rust/src/lib.rs` `is_ascii_stl`: a header without zero bytes counts as text. | New test `probe_ascii_stl_with_long_solid_name` failed before, passes after. |
| F2 | Low | With several Blender versions in `Program Files`, the first folder listed (normally the oldest) was used. | `scripts/Cpp/src/MeshConverter.cpp` `findInDefaultBlenderFolders`: pick the highest version. | Builds and suites pass. Selection among several versions is **not** tested. |

Fixed later the same day: the replace prompt now also covers side files (`.mtl`, `.bin`, `<name>_textures/`); regression test `testExistingSideFilesAreReported`.

## Fixed in a later pass

- Viewer OBJ loader: triangles that name a missing vertex are left out and reported (test `testObjBadFaceIndexIsReported`).
- Upper-case ASCII STL keywords are accepted by the probe, viewer and converter (tests `testUpperCaseAsciiStl`, `probe_upper_case_ascii_stl`).
- `.hdr` files chosen in the window are decoded on a worker thread (not tested in the GUI).
- The converter window has a CANCEL button (not tested in the GUI).

## Still open

- File-type registration covers five formats (needs icons for the others).
- No repository `LICENSE` and no Qt (LGPL) notice in the package: the owner's decision.

## Checks run

`scripts/PowerShell/build.ps1 -RunTests` (MSVC, Qt 6.12.1), after the fixes: Rust 13 passed, `pv_tests` and `pv_converter_tests` passed, pytest 4 passed.

## Coverage

- Read: Rust probe and path resolver, C++ bridge, model loaders (glTF, OBJ, STL, PLY, FBX, Assimp, Blender), converter, viewer controller, viewport item, camera, picking, part splitting, triangle order, `main.cpp`, PowerShell scripts, CI workflow, part of `ConverterWindow.qml`. Some long files were read in sections, not line by line in full.
- Not reviewed: `Renderer.cpp`, `Accumulator.cpp`, `EnvironmentFilter.cpp`, `GltfDraco.cpp`, headers, other QML, Python scripts, `third_party/`.
- Not run: static analyzers, sanitizers, fuzzing, dependency or performance analysis, manual GUI testing.
