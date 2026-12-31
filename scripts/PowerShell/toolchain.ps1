# Shared toolchain setup: MSVC Qt + Visual Studio tools. Dot-source this file.
# Set PV_QT_DIR to use a Qt kit in another folder.

$QtDir = if ($env:PV_QT_DIR) { $env:PV_QT_DIR } else { "E:\Tools\Frameworks\Qt\6.12.1\msvc2022_64" }
$QtBin = Join-Path $QtDir "bin"

function Enter-PvToolchain {
    if (-not (Test-Path (Join-Path $QtDir "lib\cmake\Qt6\Qt6Config.cmake"))) {
        throw "Qt not found at $QtDir. Plug in the drive that holds Qt, or set PV_QT_DIR."
    }
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vs) { throw "Visual Studio with the C++ x64 tools was not found." }
    # The dev shell script calls vswhere by name.
    $env:PATH = "$(Split-Path $vswhere);$env:PATH"
    & (Join-Path $vs "Common7\Tools\Launch-VsDevShell.ps1") -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null

    $ext = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\CMake"
    $script:CMakeExe = Join-Path $ext "CMake\bin\cmake.exe"
    $script:NinjaExe = Join-Path $ext "Ninja\ninja.exe"
    $env:PATH = "$QtBin;$env:PATH"

    # Use the rustup MSVC toolchain even if another cargo (MSYS2) is first on PATH.
    $script:RustTarget = "x86_64-pc-windows-msvc"
    $toolchain = "stable-$RustTarget"
    $script:Cargo = rustup which --toolchain $toolchain cargo
    if (-not $script:Cargo) { throw "Rust toolchain $toolchain is missing. Run: rustup toolchain install $toolchain" }
    $env:RUSTC = rustup which --toolchain $toolchain rustc
    $env:RUSTDOC = rustup which --toolchain $toolchain rustdoc
}
