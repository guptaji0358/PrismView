# PrismView Project Memory — Index

Navigation entry point for PrismView (native Windows 3D model viewer). Read this index first, then load only the memory files relevant to your task. Current source code and configuration remain authoritative.

## Memory Files

| File | Purpose & Scope |
|---|---|
| [overview.md](overview.md) | Product purpose, strictly read-only viewer scope, implemented vs. planned capabilities |
| [architecture.md](architecture.md) | Layer boundaries, Rust ↔ C++ C ABI (`pv_core.dll`), OpenGL 3.3 FBO rendering, async load cancellation, Blender licensing boundary |
| [modules.md](modules.md) | Directory layout, key entry points, and per-file responsibilities across `scripts/` (Rust, Cpp, Qml, Tests) and `third_party/` |
| [build-and-test.md](build-and-test.md) | Verified Windows MSVC toolchain (Rust + Qt 6.12.1 msvc2022_64), build/run scripts, automated test suites, toolchain quirks |
| [conventions-and-limits.md](conventions-and-limits.md) | Working rules, verified limitations, known issues, and pointers to `.claude/docs/` |

## Task-to-Memory Guide

- **Adding/modifying a 3D format loader:** Read [architecture.md](architecture.md), [modules.md](modules.md), and [conventions-and-limits.md](conventions-and-limits.md).
- **Changing Rust core or C ABI (`pv_core.h`):** Read [architecture.md](architecture.md) and [build-and-test.md](build-and-test.md).
- **Rendering, shaders, camera, or GPU cleanup:** Read [architecture.md](architecture.md) and [modules.md](modules.md).
- **UI/QML changes:** Read [overview.md](overview.md) and [modules.md](modules.md).
- **Build failures, packaging, or test runs:** Read [build-and-test.md](build-and-test.md).

## Authoritative Docs (`.claude/docs/`)

Detailed standalone documentation lives under `.claude/docs/` (`README.md`, `ARCHITECTURE.md`, `BUILD.md`, `DEPENDENCIES.md`, `THIRD_PARTY_LICENSES.md`, `DEVELOPMENT.md`, `TESTING.md`, `ROADMAP.md`). Memory summarizes and links to them without duplicating full content.

## Relationships

- `architecture.md` explains *why* components are separated; `modules.md` maps *where* they live.
- `build-and-test.md` records the verified environment constraints that motivated the `cdylib` ABI decision in `architecture.md`.
- `conventions-and-limits.md` tracks gaps between `overview.md`'s implemented scope and `.claude/docs/ROADMAP.md`.
