# Build Instructions — PrismView

## Verified Toolchain (Windows x64)

| Tool | Verified Location / Version |
|---|---|
| Rust / Cargo | `rustc 1.100.0`, `cargo 1.100.0` (`x86_64-pc-windows-gnu`, MSYS2) |
| Qt 6 | `D:\Library\Qt6\6.12.1\mingw_64` (Qt 6.12.1 MinGW 64-bit) |
| C/C++ Compiler | `D:\Library\Qt6\Tools\mingw1510_64\bin\g++.exe` (MinGW-w64 GCC 15.1.0) |
| CMake | `D:\Library\Qt6\Tools\CMake_64\bin\cmake.exe` (3.30.5) |
| Ninja | `D:\Library\Qt6\Tools\Ninja\ninja.exe` |
| Python | Python 3.13.15 (`pytest` 9.1.1) |

Check your environment:

```powershell
.\scripts\check_env.ps1
```

## Automated Build (Recommended)

```powershell
# Release build (Rust core + C++/Qt6 app + C++ tests)
.\build.ps1

# Build and run Rust, C++, and Python smoke tests
.\build.ps1 -RunTests

# Debug build
.\build.ps1 -Config Debug
```

Output binaries:
- `build\bin\PrismView.exe`
- `build\bin\pv_core.dll` (copied automatically next to executable)
- `build\bin\pv_tests.exe`

## Running

If Qt/MinGW are not on your global `PATH`, run from PowerShell with:

```powershell
$env:PATH = "D:\Library\Qt6\Tools\mingw1510_64\bin;D:\Library\Qt6\6.12.1\mingw_64\bin;$env:PATH"
.\build\bin\PrismView.exe
```

You can also pass a model path directly:

```powershell
.\build\bin\PrismView.exe path\to\model.glb
```

## Note on MSVC Kit
Visual Studio 2026 and `D:\Library\Qt6\6.12.0\msvc2022_64` are present on this machine, but `rustup` / `x86_64-pc-windows-msvc` target is not installed. Therefore the build intentionally targets the unified **GNU ABI** (`x86_64-pc-windows-gnu` + Qt 6.12.1 MinGW).
