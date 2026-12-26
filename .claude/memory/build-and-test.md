# Build, Run & Test — PrismView

## Verified Windows Toolchain

| Tool | Verified Path / Version |
|---|---|
| Rust / Cargo | `rustc 1.100.0`, `cargo 1.100.0` (`x86_64-pc-windows-gnu`, MSYS2) |
| Qt 6 | `D:\Library\Qt6\6.12.1\mingw_64` (Qt 6.12.1 MinGW 64-bit) |
| C/C++ Compiler | `D:\Library\Qt6\Tools\mingw1510_64\bin\g++.exe` (GCC 15.1.0) |
| CMake | `D:\Library\Qt6\Tools\CMake_64\bin\cmake.exe` (3.30.5) |
| Ninja | `D:\Library\Qt6\Tools\Ninja\ninja.exe` |
| Python / pytest | Python 3.13.15 / pytest 9.1.1 |
| GPU (dev host) | Intel(R) UHD Graphics (driver `32.0.101.7076`) |

Visual Studio Community 2026 and `D:\Library\Qt6\6.12.0\msvc2022_64` are also installed, but `rustup` / MSVC Rust target are not present, so the build targets the unified **GNU ABI**.

## Build & Run Commands

```powershell
# Check installed tools
.\scripts\check_env.ps1

# Full Release build (Rust core + C++/Qt6 app + C++ tests)
.\build.ps1

# Full build + Rust, C++, and Python smoke tests
.\build.ps1 -RunTests

# Rebuild C++/Qt6 only (skip Cargo) + run tests
.\build.ps1 -SkipRust -RunTests

# Rebuild + auto-launch GUI (forwards optional CLI args)
.\run.bat [path\to\model.glb]
```

## Runtime Outputs

- `build\bin\PrismView.exe` — main desktop executable.
- `build\bin\pv_core.dll` — copied post-build from `core\target\release\`.
- `build\bin\pv_tests.exe` — C++ test binary.

If launching `PrismView.exe` directly without `run.bat`, prepend `D:\Library\Qt6\Tools\mingw1510_64\bin;D:\Library\Qt6\6.12.1\mingw_64\bin` to `PATH`.

## Verified Test Baseline (v0.1.0)

Last verified full run (`build.ps1 -SkipRust -RunTests`, on `c844c44`, which includes the dropdown overlay from `f3b6041`):
- **Rust (`cargo test` in `core/`):** 10 passed, 0 failed (format probing, GLB/STL headers, FBX status, generation tokens, recent files ring, relative-path guard).
- **C++ (`pv_tests.exe`):** `ALL C++ TESTS PASSED.` (bridge, camera/ortho, repeated cube cleanup, OBJ/MTL quad triangulation + missing texture warning, ASCII STL, invalid/empty/missing/FBX files, animated GLB matrix eval, out-of-order glTF parent/child world matrices and cycle guard).
- **Python (`pytest tests/python -v`):** 3 passed (artifacts, `pv_tests.exe` with generated `animated_cube.glb`, `PrismView.exe --smoke-quit-ms 1200 animated_cube.glb` exit 0).

## Build Quirks to Remember

- In PowerShell scripts passing `-D` flags to CMake, quote `"-DCMAKE_BUILD_TYPE=$Config"` so PowerShell expands `$Config` instead of passing a literal string to Ninja rules.
- `CMAKE_PREFIX_PATH` may emit a benign `Could NOT find WrapVulkanHeaders` message; Vulkan is not used.

Authoritative docs: [../docs/BUILD.md](../docs/BUILD.md), [../docs/TESTING.md](../docs/TESTING.md).
