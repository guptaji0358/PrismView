# Development Guide — PrismView

## Repository Layout

```text
PrismView/
├── scripts/
│   ├── Cpp/         # C++17 engine library (include/, src/) and main/ entry point
│   ├── Qml/         # Qt 6 / QML executable (PrismView)
│   ├── Rust/        # Rust core crate (cdylib + C ABI header pv_core.h)
│   ├── Resources/   # Icons, .qrc, .rc
│   ├── Themes/      # Design-token presets
│   ├── PowerShell/  # Build, toolchain, packaging, file-type scripts
│   ├── Python/      # Theme and icon generators
│   └── Tests/       # C++ tests, pytest smoke suite, assets/
├── third_party/     # Permissive libs + LICENSE files; blender/ is GPL reference source (not built)
├── website/         # Static site
├── docs/            # Progress reports
└── out/             # Build output (ignored)
```

## Working Rules
- Keep `scripts/Rust/` free of unnecessary crate dependencies unless justified in `DEPENDENCIES.md`.
- Any change to `scripts/Rust/include/pv_core.h` must remain ABI-synchronized with `scripts/Rust/src/lib.rs` and `scripts/Cpp/src/CoreBridge.cpp`.
- Keep all GPU calls inside `scripts/Cpp/src/Renderer.cpp` / `ViewportItem.cpp` (Scene Graph render thread).
- Never commit `out/`, `scripts/Rust/target/`, downloaded large 3D assets, or generated fixture files.
- Update `ROADMAP.md` and `README.md` only when features are actually implemented and tested.
