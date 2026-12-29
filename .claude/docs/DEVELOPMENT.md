# Development Guide — PrismView

## Repository Layout

```text
3D-Player/
├── core/          # Rust core crate (cdylib + C ABI header pv_core.h)
├── engine/        # C++17 static library (math, loaders, camera, OpenGL renderer, controller)
├── app/           # Qt 6 / QML executable (PrismView)
├── third_party/   # Permissive libs + LICENSE files; blender/ is GPL reference source (not built)
├── tests/         # C++ engine tests + Python fixture generator & pytest smoke suite
└── scripts/       # Environment check scripts
```

## Working Rules
- Keep `core/` free of unnecessary crate dependencies unless justified in `DEPENDENCIES.md`.
- Any change to `core/include/pv_core.h` must remain ABI-synchronized with `core/src/lib.rs` and `engine/src/CoreBridge.cpp`.
- Keep all GPU calls inside `engine/src/Renderer.cpp` / `ViewportItem.cpp` (Scene Graph render thread).
- Never commit `build/`, `core/target/`, downloaded large 3D assets, or generated fixture files.
- Update `ROADMAP.md` and `README.md` only when features are actually implemented and tested.
